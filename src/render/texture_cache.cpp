#include "render/texture_cache.h"

#include <imgui_impl_vulkan.h>

#include <cstring>
#include <stdexcept>
#include <vector>

#include "core/log.h"
#include "xr/vulkan_context.h"

namespace hud {

TextureCache::TextureCache(VulkanContext& vk, size_t capacity, int uploadsPerFrame)
    : vk_(vk), capacity_(capacity), uploadsPerFrame_(uploadsPerFrame) {
  VkSamplerCreateInfo info{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
  info.magFilter = VK_FILTER_LINEAR;
  info.minFilter = VK_FILTER_LINEAR;
  info.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
  info.addressModeU = info.addressModeV = info.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
  info.maxLod = 1.0f;
  HUD_VK_CHECK(vkCreateSampler(vk_.device(), &info, nullptr, &sampler_));
}

TextureCache::~TextureCache() {
  vkDeviceWaitIdle(vk_.device());
  for (auto& [key, e] : entries_) destroy(e);
  vkDestroySampler(vk_.device(), sampler_, nullptr);
}

void TextureCache::beginFrame() {
  ++frame_;
  uploadsLeft_ = uploadsPerFrame_;
  if (entries_.size() <= capacity_) return;
  // Rendering is synchronous (submitAndWait), so nothing older than the
  // previous frame can still be in use by the GPU.
  for (auto it = entries_.begin(); it != entries_.end() && entries_.size() > capacity_;) {
    if (it->second.lastFrame + 1 < frame_) {
      destroy(it->second);
      it = entries_.erase(it);
    } else {
      ++it;
    }
  }
}

ImTextureID TextureCache::texture(const std::string& key, const Image& image) {
  if (auto it = entries_.find(key); it != entries_.end()) {
    it->second.lastFrame = frame_;
    return reinterpret_cast<ImTextureID>(it->second.set);
  }
  if (uploadsLeft_ <= 0 || image.width <= 0 || image.height <= 0) return 0;
  --uploadsLeft_;
  Entry e;
  if (!upload(image, e)) return 0;
  e.lastFrame = frame_;
  return reinterpret_cast<ImTextureID>(entries_.emplace(key, e).first->second.set);
}

uint32_t TextureCache::memoryType(uint32_t bits, VkMemoryPropertyFlags flags) const {
  VkPhysicalDeviceMemoryProperties props;
  vkGetPhysicalDeviceMemoryProperties(vk_.physicalDevice(), &props);
  for (uint32_t i = 0; i < props.memoryTypeCount; ++i) {
    if ((bits & (1u << i)) && (props.memoryTypes[i].propertyFlags & flags) == flags) return i;
  }
  throw std::runtime_error("no suitable Vulkan memory type");
}

bool TextureCache::upload(const Image& img, Entry& e) {
  VkDevice dev = vk_.device();
  const VkDeviceSize bytes = img.rgba.size();

  // Staging buffer with the pixels.
  VkBuffer staging = VK_NULL_HANDLE;
  VkDeviceMemory stagingMem = VK_NULL_HANDLE;
  VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
  bi.size = bytes;
  bi.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
  HUD_VK_CHECK(vkCreateBuffer(dev, &bi, nullptr, &staging));
  VkMemoryRequirements req;
  vkGetBufferMemoryRequirements(dev, staging, &req);
  VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
  ai.allocationSize = req.size;
  ai.memoryTypeIndex = memoryType(req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                                          VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
  HUD_VK_CHECK(vkAllocateMemory(dev, &ai, nullptr, &stagingMem));
  HUD_VK_CHECK(vkBindBufferMemory(dev, staging, stagingMem, 0));
  void* mapped = nullptr;
  HUD_VK_CHECK(vkMapMemory(dev, stagingMem, 0, bytes, 0, &mapped));
  std::memcpy(mapped, img.rgba.data(), bytes);
  vkUnmapMemory(dev, stagingMem);

  // Device image. Tile bytes are sRGB-encoded and the panels render through
  // a UNORM view, so a UNORM texture passes them through unchanged.
  VkImageCreateInfo ii{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
  ii.imageType = VK_IMAGE_TYPE_2D;
  ii.format = VK_FORMAT_R8G8B8A8_UNORM;
  ii.extent = {static_cast<uint32_t>(img.width), static_cast<uint32_t>(img.height), 1};
  ii.mipLevels = 1;
  ii.arrayLayers = 1;
  ii.samples = VK_SAMPLE_COUNT_1_BIT;
  ii.tiling = VK_IMAGE_TILING_OPTIMAL;
  ii.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
  ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  HUD_VK_CHECK(vkCreateImage(dev, &ii, nullptr, &e.image));
  vkGetImageMemoryRequirements(dev, e.image, &req);
  ai.allocationSize = req.size;
  ai.memoryTypeIndex = memoryType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
  HUD_VK_CHECK(vkAllocateMemory(dev, &ai, nullptr, &e.memory));
  HUD_VK_CHECK(vkBindImageMemory(dev, e.image, e.memory, 0));

  vk_.submitAndWait([&](VkCommandBuffer cmd) {
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = e.image;
    b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                         0, 0, nullptr, 0, nullptr, 1, &b);
    VkBufferImageCopy region{};
    region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.imageExtent = ii.extent;
    vkCmdCopyBufferToImage(cmd, staging, e.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    b.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                         VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
  });
  vkDestroyBuffer(dev, staging, nullptr);
  vkFreeMemory(dev, stagingMem, nullptr);

  VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
  vi.image = e.image;
  vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
  vi.format = ii.format;
  vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
  HUD_VK_CHECK(vkCreateImageView(dev, &vi, nullptr, &e.view));

  e.set = ImGui_ImplVulkan_AddTexture(sampler_, e.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  if (e.set == VK_NULL_HANDLE) {
    HUD_WARN("out of ImGui texture descriptors");
    destroy(e);
    return false;
  }
  return true;
}

void TextureCache::destroy(Entry& e) {
  VkDevice dev = vk_.device();
  if (e.set) ImGui_ImplVulkan_RemoveTexture(e.set);
  if (e.view) vkDestroyImageView(dev, e.view, nullptr);
  if (e.image) vkDestroyImage(dev, e.image, nullptr);
  if (e.memory) vkFreeMemory(dev, e.memory, nullptr);
  e = {};
}

}  // namespace hud

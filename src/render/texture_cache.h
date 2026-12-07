#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

#include "hud/texture_source.h"
#include "xr/xr_includes.h"

namespace hud {

class VulkanContext;

// GPU copies of images for one ImGui surface. Must be used, and destroyed,
// while that surface's ImGui context is current.
class TextureCache final : public TextureSource {
 public:
  TextureCache(VulkanContext& vk, size_t capacity, int uploadsPerFrame);
  ~TextureCache() override;
  TextureCache(const TextureCache&) = delete;
  TextureCache& operator=(const TextureCache&) = delete;

  // Call once per frame before drawing: frees textures beyond capacity that
  // were not drawn last frame.
  void beginFrame();

  ImTextureID texture(const std::string& key, const Image& image) override;

 private:
  struct Entry {
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkDescriptorSet set = VK_NULL_HANDLE;
    uint64_t lastFrame = 0;
  };

  bool upload(const Image& image, Entry& out);
  void destroy(Entry& e);
  uint32_t memoryType(uint32_t bits, VkMemoryPropertyFlags flags) const;

  VulkanContext& vk_;
  size_t capacity_;
  int uploadsPerFrame_;
  int uploadsLeft_ = 0;
  uint64_t frame_ = 0;
  VkSampler sampler_ = VK_NULL_HANDLE;
  std::unordered_map<std::string, Entry> entries_;
};

}  // namespace hud

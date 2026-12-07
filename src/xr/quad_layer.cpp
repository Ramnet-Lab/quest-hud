#include "xr/quad_layer.h"

#include <algorithm>

#include "core/log.h"
#include "xr/vulkan_context.h"

namespace hud {
namespace {

struct FormatChoice {
  VkFormat swapchain;  // format the runtime allocates
  VkFormat view;       // format we render through
  bool mutableFormat;
};

// ImGui writes sRGB-encoded colours. With an sRGB swapchain we render through
// a UNORM view so the bytes are stored as-is and the compositor decodes them
// correctly; otherwise fall back to a plain UNORM swapchain.
FormatChoice chooseFormat(XrInstance instance, XrSession session) {
  uint32_t n = 0;
  HUD_XR_CHECK(instance, xrEnumerateSwapchainFormats(session, 0, &n, nullptr));
  std::vector<int64_t> formats(n);
  HUD_XR_CHECK(instance, xrEnumerateSwapchainFormats(session, n, &n, formats.data()));
  auto has = [&](VkFormat f) { return std::find(formats.begin(), formats.end(), f) != formats.end(); };

  if (has(VK_FORMAT_R8G8B8A8_SRGB)) return {VK_FORMAT_R8G8B8A8_SRGB, VK_FORMAT_R8G8B8A8_UNORM, true};
  if (has(VK_FORMAT_B8G8R8A8_SRGB)) return {VK_FORMAT_B8G8R8A8_SRGB, VK_FORMAT_B8G8R8A8_UNORM, true};
  if (has(VK_FORMAT_R8G8B8A8_UNORM)) return {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM, false};
  if (has(VK_FORMAT_B8G8R8A8_UNORM)) return {VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_B8G8R8A8_UNORM, false};
  throw std::runtime_error("no usable 8-bit RGBA swapchain format");
}

VkRenderPass createRenderPass(VkDevice device, VkFormat format) {
  VkAttachmentDescription color{};
  color.format = format;
  color.samples = VK_SAMPLE_COUNT_1_BIT;
  color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
  color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
  color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
  color.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  color.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;  // what OpenXR expects on release

  VkAttachmentReference ref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
  VkSubpassDescription subpass{};
  subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
  subpass.colorAttachmentCount = 1;
  subpass.pColorAttachments = &ref;

  VkSubpassDependency dep{};
  dep.srcSubpass = VK_SUBPASS_EXTERNAL;
  dep.dstSubpass = 0;
  dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
  dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
  dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

  VkRenderPassCreateInfo info{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
  info.attachmentCount = 1;
  info.pAttachments = &color;
  info.subpassCount = 1;
  info.pSubpasses = &subpass;
  info.dependencyCount = 1;
  info.pDependencies = &dep;
  VkRenderPass rp;
  HUD_VK_CHECK(vkCreateRenderPass(device, &info, nullptr, &rp));
  return rp;
}

}  // namespace

QuadLayer::QuadLayer(XrInstance instance, XrSession session, VulkanContext& vk, const Spec& spec)
    : instance_(instance), device_(vk.device()), spec_(spec) {
  const FormatChoice fmt = chooseFormat(instance, session);

  XrSwapchainCreateInfo info{XR_TYPE_SWAPCHAIN_CREATE_INFO};
  info.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT;
  if (fmt.mutableFormat) info.usageFlags |= XR_SWAPCHAIN_USAGE_MUTABLE_FORMAT_BIT;
  info.format = fmt.swapchain;
  info.sampleCount = 1;
  info.width = spec.widthPx;
  info.height = spec.heightPx;
  info.faceCount = 1;
  info.arraySize = 1;
  info.mipCount = 1;
  HUD_XR_CHECK(instance, xrCreateSwapchain(session, &info, &swapchain_));

  renderPass_ = createRenderPass(device_, fmt.view);

  uint32_t n = 0;
  HUD_XR_CHECK(instance, xrEnumerateSwapchainImages(swapchain_, 0, &n, nullptr));
  std::vector<XrSwapchainImageVulkan2KHR> xrImages(n, {XR_TYPE_SWAPCHAIN_IMAGE_VULKAN2_KHR});
  HUD_XR_CHECK(instance, xrEnumerateSwapchainImages(
                             swapchain_, n, &n,
                             reinterpret_cast<XrSwapchainImageBaseHeader*>(xrImages.data())));

  for (const auto& xi : xrImages) {
    Image img{xi.image, VK_NULL_HANDLE, VK_NULL_HANDLE};
    VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    view.image = xi.image;
    view.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view.format = fmt.view;
    view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    HUD_VK_CHECK(vkCreateImageView(device_, &view, nullptr, &img.view));

    VkFramebufferCreateInfo fb{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    fb.renderPass = renderPass_;
    fb.attachmentCount = 1;
    fb.pAttachments = &img.view;
    fb.width = spec.widthPx;
    fb.height = spec.heightPx;
    fb.layers = 1;
    HUD_VK_CHECK(vkCreateFramebuffer(device_, &fb, nullptr, &img.framebuffer));
    images_.push_back(img);
  }
  HUD_INFO("quad layer %ux%u px, %zu images, format %d", spec.widthPx, spec.heightPx,
           images_.size(), static_cast<int>(fmt.swapchain));
}

QuadLayer::~QuadLayer() {
  vkDeviceWaitIdle(device_);
  for (auto& img : images_) {
    vkDestroyFramebuffer(device_, img.framebuffer, nullptr);
    vkDestroyImageView(device_, img.view, nullptr);
  }
  vkDestroyRenderPass(device_, renderPass_, nullptr);
  if (swapchain_) xrDestroySwapchain(swapchain_);
}

uint32_t QuadLayer::acquire() {
  uint32_t index = 0;
  XrSwapchainImageAcquireInfo acquireInfo{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
  HUD_XR_CHECK(instance_, xrAcquireSwapchainImage(swapchain_, &acquireInfo, &index));
  XrSwapchainImageWaitInfo waitInfo{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
  waitInfo.timeout = XR_INFINITE_DURATION;
  HUD_XR_CHECK(instance_, xrWaitSwapchainImage(swapchain_, &waitInfo));
  return index;
}

void QuadLayer::release() {
  XrSwapchainImageReleaseInfo releaseInfo{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
  HUD_XR_CHECK(instance_, xrReleaseSwapchainImage(swapchain_, &releaseInfo));
}

const XrCompositionLayerBaseHeader* QuadLayer::composition(XrSpace space) {
  layer_ = {XR_TYPE_COMPOSITION_LAYER_QUAD};
  // ImGui output blended onto a transparent clear is already premultiplied.
  layer_.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
  layer_.space = space;
  layer_.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
  layer_.subImage.swapchain = swapchain_;
  layer_.subImage.imageRect = {{0, 0},
                               {static_cast<int32_t>(spec_.widthPx), static_cast<int32_t>(spec_.heightPx)}};
  layer_.pose.position = {pose_.position.x, pose_.position.y, pose_.position.z};
  layer_.pose.orientation = {pose_.orientation.x, pose_.orientation.y, pose_.orientation.z,
                             pose_.orientation.w};
  layer_.size = {spec_.widthMeters * scale_, spec_.heightMeters * scale_};
  return reinterpret_cast<const XrCompositionLayerBaseHeader*>(&layer_);
}

}  // namespace hud

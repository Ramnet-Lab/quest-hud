#pragma once

#include <vector>

#include "core/math.h"
#include "xr/xr_includes.h"

namespace hud {

class VulkanContext;

// A flat panel composited by the runtime (an OpenXR quad layer) with its own
// swapchain. The runtime samples it directly, so text stays sharp.
class QuadLayer {
 public:
  struct Spec {
    uint32_t widthPx;
    uint32_t heightPx;
    float widthMeters;
    float heightMeters;
  };

  QuadLayer(XrInstance instance, XrSession session, VulkanContext& vk, const Spec& spec);
  ~QuadLayer();
  QuadLayer(const QuadLayer&) = delete;
  QuadLayer& operator=(const QuadLayer&) = delete;

  // Acquire the next swapchain image (blocks until ready); returns its index.
  uint32_t acquire();
  void release();

  VkRenderPass renderPass() const { return renderPass_; }
  VkFramebuffer framebuffer(uint32_t index) const { return images_[index].framebuffer; }
  VkExtent2D extent() const { return {spec_.widthPx, spec_.heightPx}; }
  uint32_t imageCount() const { return static_cast<uint32_t>(images_.size()); }

  void setPose(const Pose& pose) { pose_ = pose; }
  void setVisible(bool visible) { visible_ = visible; }
  // Shown size relative to Spec (the swapchain resolution is unchanged).
  void setScale(float scale) { scale_ = scale; }
  bool visible() const { return visible_; }

  // Composition data for xrEndFrame, posed in `space`. Valid until next call.
  const XrCompositionLayerBaseHeader* composition(XrSpace space);

 private:
  struct Image {
    VkImage image;
    VkImageView view;
    VkFramebuffer framebuffer;
  };

  XrInstance instance_;
  VkDevice device_;
  Spec spec_;
  XrSwapchain swapchain_ = XR_NULL_HANDLE;
  VkRenderPass renderPass_ = VK_NULL_HANDLE;
  std::vector<Image> images_;
  Pose pose_;
  bool visible_ = true;
  float scale_ = 1.0f;
  XrCompositionLayerQuad layer_{XR_TYPE_COMPOSITION_LAYER_QUAD};
};

}  // namespace hud

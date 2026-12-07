#pragma once

#include <functional>

#include "xr/xr_includes.h"

namespace hud {

// Vulkan instance and device created through XR_KHR_vulkan_enable2, so the
// OpenXR runtime picks the GPU and adds the extensions it needs.
class VulkanContext {
 public:
  VulkanContext(XrInstance xrInstance, XrSystemId systemId);
  ~VulkanContext();
  VulkanContext(const VulkanContext&) = delete;
  VulkanContext& operator=(const VulkanContext&) = delete;

  VkInstance instance() const { return instance_; }
  VkPhysicalDevice physicalDevice() const { return physicalDevice_; }
  VkDevice device() const { return device_; }
  uint32_t queueFamily() const { return queueFamily_; }
  VkQueue queue() const { return queue_; }

  XrGraphicsBindingVulkan2KHR graphicsBinding() const;

  // Records commands into a one-shot buffer, submits, and waits for it.
  void submitAndWait(const std::function<void(VkCommandBuffer)>& record);

 private:
  void createInstance(XrInstance xr, XrSystemId system);
  void createDevice(XrInstance xr, XrSystemId system);

  VkInstance instance_ = VK_NULL_HANDLE;
  VkPhysicalDevice physicalDevice_ = VK_NULL_HANDLE;
  VkDevice device_ = VK_NULL_HANDLE;
  uint32_t queueFamily_ = 0;
  VkQueue queue_ = VK_NULL_HANDLE;
  VkCommandPool commandPool_ = VK_NULL_HANDLE;
  VkCommandBuffer commandBuffer_ = VK_NULL_HANDLE;
  VkFence fence_ = VK_NULL_HANDLE;
};

}  // namespace hud

#include "xr/vulkan_context.h"

#include <cstring>
#include <vector>

#include "core/log.h"

namespace hud {
namespace {

template <class Fn>
Fn loadXr(XrInstance xr, const char* name) {
  PFN_xrVoidFunction fn = nullptr;
  HUD_XR_CHECK(xr, xrGetInstanceProcAddr(xr, name, &fn));
  return reinterpret_cast<Fn>(fn);
}

bool hasInstanceExtension(const char* name) {
  uint32_t n = 0;
  vkEnumerateInstanceExtensionProperties(nullptr, &n, nullptr);
  std::vector<VkExtensionProperties> props(n);
  vkEnumerateInstanceExtensionProperties(nullptr, &n, props.data());
  for (const auto& p : props)
    if (std::strcmp(p.extensionName, name) == 0) return true;
  return false;
}

bool hasDeviceExtension(VkPhysicalDevice pd, const char* name) {
  uint32_t n = 0;
  vkEnumerateDeviceExtensionProperties(pd, nullptr, &n, nullptr);
  std::vector<VkExtensionProperties> props(n);
  vkEnumerateDeviceExtensionProperties(pd, nullptr, &n, props.data());
  for (const auto& p : props)
    if (std::strcmp(p.extensionName, name) == 0) return true;
  return false;
}

}  // namespace

VulkanContext::VulkanContext(XrInstance xr, XrSystemId system) {
  createInstance(xr, system);
  createDevice(xr, system);

  VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
  poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
  poolInfo.queueFamilyIndex = queueFamily_;
  HUD_VK_CHECK(vkCreateCommandPool(device_, &poolInfo, nullptr, &commandPool_));

  VkCommandBufferAllocateInfo alloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
  alloc.commandPool = commandPool_;
  alloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  alloc.commandBufferCount = 1;
  HUD_VK_CHECK(vkAllocateCommandBuffers(device_, &alloc, &commandBuffer_));

  VkFenceCreateInfo fenceInfo{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
  HUD_VK_CHECK(vkCreateFence(device_, &fenceInfo, nullptr, &fence_));
}

VulkanContext::~VulkanContext() {
  if (device_) {
    vkDeviceWaitIdle(device_);
    vkDestroyFence(device_, fence_, nullptr);
    vkDestroyCommandPool(device_, commandPool_, nullptr);
    vkDestroyDevice(device_, nullptr);
  }
  if (instance_) vkDestroyInstance(instance_, nullptr);
}

void VulkanContext::createInstance(XrInstance xr, XrSystemId system) {
  // Required by the spec before any session is created.
  auto getRequirements = loadXr<PFN_xrGetVulkanGraphicsRequirements2KHR>(
      xr, "xrGetVulkanGraphicsRequirements2KHR");
  XrGraphicsRequirementsVulkan2KHR req{XR_TYPE_GRAPHICS_REQUIREMENTS_VULKAN2_KHR};
  HUD_XR_CHECK(xr, getRequirements(xr, system, &req));

  VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
  app.pApplicationName = "QuestHud";
  app.pEngineName = "QuestHud";
  app.apiVersion = VK_API_VERSION_1_1;

  std::vector<const char*> exts;
  VkInstanceCreateInfo info{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
  // MoltenVK (macOS) only enumerates when portability is requested.
  if (hasInstanceExtension(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME)) {
    exts.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
    info.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
  }
  info.pApplicationInfo = &app;
  info.enabledExtensionCount = static_cast<uint32_t>(exts.size());
  info.ppEnabledExtensionNames = exts.data();

  auto createInstance = loadXr<PFN_xrCreateVulkanInstanceKHR>(xr, "xrCreateVulkanInstanceKHR");
  XrVulkanInstanceCreateInfoKHR xrInfo{XR_TYPE_VULKAN_INSTANCE_CREATE_INFO_KHR};
  xrInfo.systemId = system;
  xrInfo.pfnGetInstanceProcAddr = &vkGetInstanceProcAddr;
  xrInfo.vulkanCreateInfo = &info;
  VkResult vkResult = VK_SUCCESS;
  HUD_XR_CHECK(xr, createInstance(xr, &xrInfo, &instance_, &vkResult));
  HUD_VK_CHECK(vkResult);
}

void VulkanContext::createDevice(XrInstance xr, XrSystemId system) {
  auto getDevice = loadXr<PFN_xrGetVulkanGraphicsDevice2KHR>(xr, "xrGetVulkanGraphicsDevice2KHR");
  XrVulkanGraphicsDeviceGetInfoKHR getInfo{XR_TYPE_VULKAN_GRAPHICS_DEVICE_GET_INFO_KHR};
  getInfo.systemId = system;
  getInfo.vulkanInstance = instance_;
  HUD_XR_CHECK(xr, getDevice(xr, &getInfo, &physicalDevice_));

  VkPhysicalDeviceProperties props;
  vkGetPhysicalDeviceProperties(physicalDevice_, &props);
  HUD_INFO("GPU: %s", props.deviceName);

  uint32_t familyCount = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice_, &familyCount, nullptr);
  std::vector<VkQueueFamilyProperties> families(familyCount);
  vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice_, &familyCount, families.data());
  bool found = false;
  for (uint32_t i = 0; i < familyCount; ++i) {
    if (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
      queueFamily_ = i;
      found = true;
      break;
    }
  }
  if (!found) throw std::runtime_error("no graphics queue family");

  const float priority = 1.0f;
  VkDeviceQueueCreateInfo queueInfo{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
  queueInfo.queueFamilyIndex = queueFamily_;
  queueInfo.queueCount = 1;
  queueInfo.pQueuePriorities = &priority;

  std::vector<const char*> exts;
  if (hasDeviceExtension(physicalDevice_, "VK_KHR_portability_subset"))
    exts.push_back("VK_KHR_portability_subset");

  VkDeviceCreateInfo info{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
  info.queueCreateInfoCount = 1;
  info.pQueueCreateInfos = &queueInfo;
  info.enabledExtensionCount = static_cast<uint32_t>(exts.size());
  info.ppEnabledExtensionNames = exts.data();

  auto createDevice = loadXr<PFN_xrCreateVulkanDeviceKHR>(xr, "xrCreateVulkanDeviceKHR");
  XrVulkanDeviceCreateInfoKHR xrInfo{XR_TYPE_VULKAN_DEVICE_CREATE_INFO_KHR};
  xrInfo.systemId = system;
  xrInfo.pfnGetInstanceProcAddr = &vkGetInstanceProcAddr;
  xrInfo.vulkanPhysicalDevice = physicalDevice_;
  xrInfo.vulkanCreateInfo = &info;
  VkResult vkResult = VK_SUCCESS;
  HUD_XR_CHECK(xr, createDevice(xr, &xrInfo, &device_, &vkResult));
  HUD_VK_CHECK(vkResult);

  vkGetDeviceQueue(device_, queueFamily_, 0, &queue_);
}

XrGraphicsBindingVulkan2KHR VulkanContext::graphicsBinding() const {
  XrGraphicsBindingVulkan2KHR b{XR_TYPE_GRAPHICS_BINDING_VULKAN2_KHR};
  b.instance = instance_;
  b.physicalDevice = physicalDevice_;
  b.device = device_;
  b.queueFamilyIndex = queueFamily_;
  b.queueIndex = 0;
  return b;
}

void VulkanContext::submitAndWait(const std::function<void(VkCommandBuffer)>& record) {
  HUD_VK_CHECK(vkResetCommandBuffer(commandBuffer_, 0));
  VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  HUD_VK_CHECK(vkBeginCommandBuffer(commandBuffer_, &begin));
  record(commandBuffer_);
  HUD_VK_CHECK(vkEndCommandBuffer(commandBuffer_));

  VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
  submit.commandBufferCount = 1;
  submit.pCommandBuffers = &commandBuffer_;
  HUD_VK_CHECK(vkResetFences(device_, 1, &fence_));
  HUD_VK_CHECK(vkQueueSubmit(queue_, 1, &submit, fence_));
  HUD_VK_CHECK(vkWaitForFences(device_, 1, &fence_, VK_TRUE, UINT64_MAX));
}

}  // namespace hud

#pragma once

// Single place that pulls in OpenXR with the Vulkan bindings enabled.
#include <vulkan/vulkan.h>

#ifndef XR_USE_GRAPHICS_API_VULKAN
#define XR_USE_GRAPHICS_API_VULKAN
#endif
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>

#include <stdexcept>
#include <string>

namespace hud {

std::string xrResultString(XrInstance instance, XrResult r);

#define HUD_XR_CHECK(instance, call)                                                      \
  do {                                                                                    \
    XrResult hud_r = (call);                                                              \
    if (XR_FAILED(hud_r))                                                                 \
      throw std::runtime_error(std::string(#call " failed: ") +                           \
                               ::hud::xrResultString((instance), hud_r));                 \
  } while (0)

#define HUD_VK_CHECK(call)                                                                \
  do {                                                                                    \
    VkResult hud_v = (call);                                                              \
    if (hud_v != VK_SUCCESS)                                                              \
      throw std::runtime_error(std::string(#call " failed: VkResult ") +                  \
                               std::to_string(static_cast<int>(hud_v)));                  \
  } while (0)

}  // namespace hud

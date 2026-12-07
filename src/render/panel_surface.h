#pragma once

#include <memory>
#include <string>

#include "render/imgui_surface.h"
#include "xr/quad_layer.h"

namespace hud {

// A composited panel and the ImGui context that draws into it.
class PanelSurface {
 public:
  PanelSurface(XrInstance instance, XrSession session, VulkanContext& vk,
               const QuadLayer::Spec& spec, const std::string& fontPath)
      : layer_(std::make_unique<QuadLayer>(instance, session, vk, spec)),
        surface_(std::make_unique<ImGuiSurface>(vk, *layer_, fontPath)) {}

  QuadLayer& layer() { return *layer_; }
  ImGuiSurface& surface() { return *surface_; }

 private:
  std::unique_ptr<QuadLayer> layer_;      // destroyed after surface_
  std::unique_ptr<ImGuiSurface> surface_;
};

}  // namespace hud

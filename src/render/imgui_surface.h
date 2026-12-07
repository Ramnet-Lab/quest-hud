#pragma once

#include <functional>
#include <memory>
#include <string>

#include "hud/hud_context.h"

struct ImGuiContext;

namespace hud {

class QuadLayer;
class TextureCache;
class VulkanContext;

// One Dear ImGui context rendering into one QuadLayer. Each panel in the HUD
// (frame, picture-in-picture app, main view) gets its own surface.
class ImGuiSurface {
 public:
  ImGuiSurface(VulkanContext& vk, QuadLayer& layer, const std::string& fontPath);
  ~ImGuiSurface();
  ImGuiSurface(const ImGuiSurface&) = delete;
  ImGuiSurface& operator=(const ImGuiSurface&) = delete;

  // Builds this frame's UI with `build` and renders it into the layer.
  void render(float dt, const std::function<void()>& build);

  const HudFonts& fonts() const { return fonts_; }
  TextureCache& textures() { return *textures_; }

 private:
  VulkanContext& vk_;
  QuadLayer& layer_;
  ImGuiContext* context_ = nullptr;
  HudFonts fonts_;
  std::unique_ptr<TextureCache> textures_;
};

}  // namespace hud

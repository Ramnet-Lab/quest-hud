#pragma once

#include <imgui.h>

#include <string>

#include "core/image.h"

namespace hud {

// Turns CPU images into textures the current panel can draw. Apps call it
// while drawing; the engine keeps one per panel surface.
class TextureSource {
 public:
  virtual ~TextureSource() = default;

  // The texture for `key`, uploading `image` the first time the key is
  // seen. Returns 0 when the upload budget for this frame is spent: draw a
  // placeholder and ask again next frame.
  virtual ImTextureID texture(const std::string& key, const Image& image) = 0;
};

}  // namespace hud

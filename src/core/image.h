#pragma once

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace hud {

// A decoded image, 8-bit RGBA, rows top to bottom.
struct Image {
  int width = 0;
  int height = 0;
  std::vector<uint8_t> rgba;
};

// Decodes PNG or JPEG bytes. Empty on failure.
std::optional<Image> decodeImage(std::string_view bytes);

}  // namespace hud

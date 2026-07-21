#include "gifcolor.h"

std::uint16_t gifRgb565(std::uint8_t red, std::uint8_t green,
                        std::uint8_t blue) {
  return static_cast<std::uint16_t>(
    ((red & 0xf8u) << 8) |
    ((green & 0xfcu) << 3) |
    (blue >> 3));
}

GifResolvedPixel gifResolvePixel(std::uint8_t paletteIndex,
                                 const std::uint16_t* palette,
                                 bool hasTransparency,
                                 std::uint8_t transparentIndex,
                                 std::uint8_t disposalMethod,
                                 std::uint16_t screenBackground) {
  if (palette == nullptr) return {};
  if (hasTransparency && paletteIndex == transparentIndex) {
    if (disposalMethod == GIF_DISPOSAL_RESTORE_BACKGROUND)
      return {true, screenBackground};
    return {};
  }
  return {true, palette[paletteIndex]};
}

#include "framework.h"
#include "gifcolor.h"
#include <cstdint>

int main() {
  // El fondo de la UI se expresa como RGB565 nativo; no byte-swappeado.
  CHECK_EQ(gifRgb565(13, 17, 23), 0x0882);

  const std::uint16_t palette[] = {0x0882, 0xf800, 0x07e0};
  GifResolvedPixel opaque = gifResolvePixel(1, palette, false, 1, 0, 0x0882);
  CHECK(opaque.draw);
  CHECK_EQ(opaque.color, 0xf800);

  // Un índice solo es transparente cuando el GIF lo declara como tal.
  GifResolvedPixel sameIndex = gifResolvePixel(1, palette, false, 1, 2, 0x0882);
  CHECK(sameIndex.draw);
  CHECK_EQ(sameIndex.color, 0xf800);

  GifResolvedPixel transparent =
    gifResolvePixel(1, palette, true, 1, 0, 0x0882);
  CHECK(!transparent.draw);

  // disposal=2 restaura el fondo real de la pantalla, no ucBackground del GIF.
  GifResolvedPixel restored =
    gifResolvePixel(1, palette, true, 1,
                    GIF_DISPOSAL_RESTORE_BACKGROUND, 0x0882);
  CHECK(restored.draw);
  CHECK_EQ(restored.color, 0x0882);

  GifResolvedPixel other = gifResolvePixel(2, palette, true, 1, 2, 0x0882);
  CHECK(other.draw);
  CHECK_EQ(other.color, 0x07e0);

  CHECK(!gifResolvePixel(0, nullptr, false, 0, 0, 0x0882).draw);

  RUN_DONE();
}

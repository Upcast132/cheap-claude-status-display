#pragma once

#include <cstdint>

constexpr std::uint8_t GIF_DISPOSAL_RESTORE_BACKGROUND = 2;

struct GifResolvedPixel {
  bool draw = false;
  std::uint16_t color = 0;
};

// Devuelve RGB565 en orden nativo (valor numérico, no bytes para SPI).
std::uint16_t gifRgb565(std::uint8_t red, std::uint8_t green,
                        std::uint8_t blue);

// Decide si un índice del GIF debe dibujarse y con qué color. Al restaurar
// fondo, la transparencia se reemplaza por el fondo real de la pantalla.
GifResolvedPixel gifResolvePixel(std::uint8_t paletteIndex,
                                 const std::uint16_t* palette,
                                 bool hasTransparency,
                                 std::uint8_t transparentIndex,
                                 std::uint8_t disposalMethod,
                                 std::uint16_t screenBackground);

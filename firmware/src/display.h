#pragma once
#include <LovyanGFX.hpp>

// Config LovyanGFX para CYD ESP32-2432S024C (ILI9341 240x320 + touch capacitivo CST820).
// El spec decía ST7789, pero la placa real trae ILI9341 (confirmado: con ST7789 la
// pantalla queda en negro; pines según board def esp32-2432S024C de esp32-smartdisplay).
// OJO: en esta unidad el CST820 no responde por I2C en ningún par de pines (barrido
// completo con wake de fábrica y pullups): controlador ausente o muerto. Se deja la
// config estándar (33/32/21/25) por si se reemplaza la placa; la UI no depende del touch.
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9341 _panel;
  lgfx::Bus_SPI      _bus;
  lgfx::Light_PWM    _light;
  lgfx::Touch_CST816S _touch;   // el driver CST816S maneja el CST820 (compatibles)
public:
  LGFX();
};

extern LGFX gfx;
void displayBegin();

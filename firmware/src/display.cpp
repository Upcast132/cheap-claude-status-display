#include "display.h"

LGFX gfx;

LGFX::LGFX() {
  {  // bus SPI del panel
    auto c = _bus.config();
    c.spi_host   = SPI2_HOST;
    c.spi_mode   = 0;
    c.freq_write = 40000000;
    c.pin_sclk = 14;   // ← set estándar CYD 2.4"C; confirmar observando F6
    c.pin_mosi = 13;
    c.pin_miso = 12;
    c.pin_dc   = 2;
    _bus.config(c);
    _panel.setBus(&_bus);
  }
  {  // panel ST7789 240x320
    auto c = _panel.config();
    c.pin_cs   = 15;
    c.pin_rst  = -1;
    c.pin_busy = -1;
    c.panel_width  = 240;
    c.panel_height = 320;
    c.offset_x = 0;
    c.offset_y = 0;
    c.invert   = false;    // ILI9341: sin inversión (el ST7789 sí la necesitaba)
    c.rgb_order = false;   // si rojo/azul se cambian, poner true
    c.readable = false;
    _panel.config(c);
  }
  {  // backlight
    auto c = _light.config();
    c.pin_bl = 27;
    c.freq = 44100;
    c.pwm_channel = 7;
    _light.config(c);
    _panel.setLight(&_light);
  }
  {  // touch capacitivo CST820 (I2C)
    auto c = _touch.config();
    c.x_min = 0; c.x_max = 239;
    c.y_min = 0; c.y_max = 319;
    c.pin_sda = 33;
    c.pin_scl = 32;
    c.pin_int = 21;
    c.pin_rst = 25;
    c.i2c_port = 0;
    c.freq = 400000;
    _touch.config(c);
    _panel.setTouch(&_touch);
  }
  setPanel(&_panel);
}

void displayBegin() {
  gfx.init();
  gfx.setRotation(1);     // horizontal 320x240
  gfx.setBrightness(160);
  gfx.fillScreen(0x0000);
}

#include "src/display.h"

// F6 — patrón de prueba para validar display + touch en la placa.
void setup() {
  Serial.begin(115200);
  delay(200);
  displayBegin();

  gfx.fillScreen(gfx.color888(13, 17, 23));         // fondo oscuro
  gfx.setTextColor(gfx.color888(88, 166, 255));     // azul
  gfx.setCursor(8, 8);
  gfx.setTextSize(2);
  gfx.print("CLAUDE");
  gfx.fillRect(8, 40, 200, 16, gfx.color888(126, 231, 135));   // barra verde
  gfx.drawRect(260, 180, 52, 52, gfx.color888(110, 118, 129)); // recuadro (placeholder gif/img)
  Serial.println("display test pattern drawn");
}

void loop() {
  int32_t x, y;
  if (gfx.getTouch(&x, &y)) {
    Serial.printf("touch %d,%d\n", x, y);
  }
  delay(50);
}

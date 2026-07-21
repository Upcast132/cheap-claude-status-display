#include "widgets.h"
#include "display.h"
#include "format.h"
#include "gifcolor.h"
#include "gifschedule.h"
#include <ctime>
#include <cstdio>
#include <LittleFS.h>
#include <TJpg_Decoder.h>
#include <AnimatedGIF.h>

static uint32_t C(int r,int g,int b){ return gfx.color888(r,g,b); }

// ---- imagen JPG (TJpg_Decoder) ----
static bool jpgOut(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t* bmp){
  gfx.pushImage(x, y, w, h, bmp);
  return true;
}
void drawImageWidget(const Widget& w, const char* path){
  TJpgDec.setJpgScale(1);
  TJpgDec.setSwapBytes(true);   // si los colores salen mal en la placa, probar false
  TJpgDec.setCallback(jpgOut);
  if (TJpgDec.drawFsJpg(w.x, w.y, path, LittleFS) != JDR_OK)
    Serial.printf("[widgets] jpg no dibujado: %s\n", path);
}

// ---- gif animado (AnimatedGIF, bitbank2) ----
// ponytail: un solo gif activo a la vez (el primero de la config); multi-gif cuando haga falta.
static AnimatedGIF gif;
static File gifFile;
static int gifX0 = 0, gifY0 = 0;
static bool gifActive = false;
static GifFrameSchedule gifSchedule;

static void* gifOpen(const char* fname, int32_t* pSize){
  gifFile = LittleFS.open(fname, "r");
  if (!gifFile) return nullptr;
  *pSize = gifFile.size();
  return (void*)&gifFile;
}
static void gifClose(void* h){ ((File*)h)->close(); }
static int32_t gifRead(GIFFILE* pF, uint8_t* buf, int32_t len){
  File* f = (File*)pF->fHandle;
  int32_t n = f->read(buf, len);
  pF->iPos = f->position();
  return n;
}
static int32_t gifSeek(GIFFILE* pF, int32_t pos){
  File* f = (File*)pF->fHandle;
  f->seek(pos);
  pF->iPos = pos;
  return pos;
}
static void pushGifSpan(int x, int y, int width, const uint16_t* pixels){
  // La paleta de AnimatedGIF es RGB565 nativo. El tipo explícito evita que
  // LovyanGFX dependa del estado global de setSwapBytes().
  gfx.pushImage(x, y, width, 1,
                reinterpret_cast<const lgfx::rgb565_t*>(pixels));
}
static void gifDraw(GIFDRAW* pDraw){
  static uint16_t line[SCREEN_W];
  int iWidth = pDraw->iWidth;
  if (iWidth + pDraw->iX + gifX0 > SCREEN_W) iWidth = SCREEN_W - pDraw->iX - gifX0;
  if (iWidth <= 0) return;
  int y = gifY0 + pDraw->iY + pDraw->y;
  if (y >= SCREEN_H) return;
  uint8_t* s = pDraw->pPixels;
  uint16_t* pal = pDraw->pPalette;
  const uint16_t screenBackground = gifRgb565(13, 17, 23);
  int spanStart = 0;
  int spanLength = 0;
  for (int x = 0; x < iWidth; x++) {
    const GifResolvedPixel pixel = gifResolvePixel(
      s[x], pal, pDraw->ucHasTransparency != 0, pDraw->ucTransparent,
      pDraw->ucDisposalMethod, screenBackground);
    if (!pixel.draw) {
      if (spanLength > 0) {
        pushGifSpan(gifX0 + pDraw->iX + spanStart, y, spanLength, line);
        spanLength = 0;
      }
      continue;
    }
    if (spanLength == 0) spanStart = x;
    line[spanLength++] = pixel.color;
  }
  if (spanLength > 0) {
    pushGifSpan(gifX0 + pDraw->iX + spanStart, y, spanLength, line);
  }
}
void clearGifs(){
  if (gifActive){ gif.close(); gifActive = false; }
  gifScheduleReset(gifSchedule);
}
void registerGif(const Widget& w, const char* path){
  clearGifs();
  // LE produce valores RGB565 nativos; pushGifSpan informa ese tipo a LovyanGFX.
  gif.begin(GIF_PALETTE_RGB565_LE);
  if (gif.open(path, gifOpen, gifClose, gifRead, gifSeek, gifDraw)){
    gifX0 = w.x; gifY0 = w.y;
    gifActive = true;
  } else {
    Serial.printf("[widgets] gif no abierto: %s\n", path);
  }
}
void gifTick(){
  if (!gifActive) return;
  const uint32_t frameStartedMs = millis();
  if (!gifScheduleDue(gifSchedule, frameStartedMs)) return;
  int delayMs = 0;
  const int result = gif.playFrame(false, &delayMs);
  gifScheduleAfterFrame(gifSchedule, frameStartedMs, delayMs);
  if (result <= 0) gif.reset();   // volver a empezar tras respetar el último delay
}

static void drawText(const Widget& w, const std::string& s, uint32_t col, int size=2){
  gfx.setTextColor(col); gfx.setTextSize(size); gfx.setCursor(w.x, w.y); gfx.print(s.c_str());
}
static void drawBar(const Widget& w, double frac){
  if(frac<0)frac=0; if(frac>1)frac=1;
  gfx.drawRect(w.x,w.y,w.w,w.h,C(48,54,61));
  gfx.fillRect(w.x+1,w.y+1,(int)((w.w-2)*frac),w.h-2,C(126,231,135));
}

static void drawResetWidget(const Widget& w, ResetPeriod period,
                            bool available, const std::string& endsAt,
                            long now) {
  const long ends = parseIsoUtc(endsAt);
  drawText(w, fmtResetLabel(period, available && ends != 0, ends - now),
           C(240,136,62), 2);
}

void renderWidgets(const std::vector<Widget>& ws, const ClaudeData& d, long now, long last){
  clearGifs();
  gfx.fillScreen(C(13,17,23));
  for (const auto& w : ws){
    if(!w.visible || !inBounds(w)) continue;
    const std::string& t=w.type;
    if(t=="uso_diario")        drawText(w, "Hoy "+fmtTokens(d.dailyTokens), C(201,209,217));
    else if(t=="uso_semanal"){
      long maxTokens=optLong(w,"max_tokens",DEFAULT_WEEKLY_BAR_MAX_TOKENS,
                             1L,2000000000L);
      drawBar(w,weeklyBarFraction(d.limitAvailable,d.weeklyPct,
                                 d.weeklyTokens,maxTokens));
                               drawText({w.id,"",w.x,(int)(w.y-16)}, "Sem "+fmtTokens(d.weeklyTokens), C(201,209,217),1); }
    else if(t=="modelo_top")   drawText(w, "Modelo: "+d.topModelDisplay, C(210,168,255));
    else if(t=="sesiones")     drawText(w, "Sesiones "+std::to_string(d.sessionsToday), C(201,209,217));
    else if(t=="costo")        { char b[24]; snprintf(b,sizeof b,"$%.2f", d.dailyCost); drawText(w, std::string(b)+" eq", C(139,148,158)); }
    else if(t=="reset_diario") drawResetWidget(
      w, ResetPeriod::Daily, d.block5hAvailable, d.block5hEndsAt, now);
    else if(t=="reset_semanal") drawResetWidget(
      w, ResetPeriod::Weekly, d.weeklyAvailable, d.weeklyEndsAt, now);
    else if(t=="reloj"){ time_t tt=now; struct tm* lt=localtime(&tt); char b[8]; strftime(b,sizeof b,"%H:%M",lt); drawText(w,b,C(139,148,158)); }
    else if(t=="ultima_actualizacion") drawText(w, last? fmtAgo(now-last):"sin datos", C(139,148,158),1);
    else if(t=="texto")        drawText(w, optStr(w,"text"), C(201,209,217));
    else if(t=="imagen"){ std::string p=optStr(w,"path"); if(!p.empty()) drawImageWidget(w, p.c_str()); }
    else if(t=="gif")   { std::string p=optStr(w,"path"); if(!p.empty()) registerGif(w, p.c_str()); }
  }
}

#include "widgets.h"
#include "display.h"
#include "format.h"
#include <ctime>
#include <cstdio>

static uint32_t C(int r,int g,int b){ return gfx.color888(r,g,b); }

static void drawText(const Widget& w, const std::string& s, uint32_t col, int size=2){
  gfx.setTextColor(col); gfx.setTextSize(size); gfx.setCursor(w.x, w.y); gfx.print(s.c_str());
}
static void drawBar(const Widget& w, double frac){
  if(frac<0)frac=0; if(frac>1)frac=1;
  gfx.drawRect(w.x,w.y,w.w,w.h,C(48,54,61));
  gfx.fillRect(w.x+1,w.y+1,(int)((w.w-2)*frac),w.h-2,C(126,231,135));
}

void renderWidgets(const std::vector<Widget>& ws, const ClaudeData& d, long now, long last){
  gfx.fillScreen(C(13,17,23));
  for (const auto& w : ws){
    if(!inBounds(w)) continue;
    const std::string& t=w.type;
    if(t=="uso_diario")        drawText(w, "Hoy "+fmtTokens(d.dailyTokens), C(201,209,217));
    else if(t=="uso_semanal"){ drawBar(w, d.limitAvailable? d.weeklyPct/100.0 : 0.5);
                               drawText({w.id,"",w.x,(int)(w.y-16)}, "Sem "+fmtTokens(d.weeklyTokens), C(201,209,217),1); }
    else if(t=="modelo_top")   drawText(w, "Modelo: "+d.topModelDisplay, C(210,168,255));
    else if(t=="sesiones")     drawText(w, "Sesiones "+std::to_string(d.sessionsToday), C(201,209,217));
    else if(t=="costo")        { char b[24]; snprintf(b,sizeof b,"$%.2f", d.dailyCost); drawText(w, std::string(b)+" eq", C(139,148,158)); }
    else if(t=="reset_countdown"){
      bool useW = d.weeklyAvailable && !d.weeklyEndsAt.empty();
      long ends = parseIsoUtc(useW? d.weeklyEndsAt : d.block5hEndsAt);
      std::string lbl = useW? "Sem " : "5h ";
      drawText(w, "Reset "+lbl+(ends? fmtCountdown(ends-now) : "-"), C(240,136,62));
    }
    else if(t=="reloj"){ time_t tt=now; struct tm* lt=localtime(&tt); char b[8]; strftime(b,sizeof b,"%H:%M",lt); drawText(w,b,C(139,148,158)); }
    else if(t=="ultima_actualizacion") drawText(w, last? fmtAgo(now-last):"sin datos", C(139,148,158),1);
    else if(t=="texto")        drawText(w, w.opt, C(201,209,217));
    // imagen/gif → Task F8
  }
}

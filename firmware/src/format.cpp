#include "format.h"
#include <cstdio>
static std::string num1(double v){ char b[16]; snprintf(b,sizeof b,"%.1f",v); std::string s=b; if(s.size()>2&&s.substr(s.size()-2)==".0") s=s.substr(0,s.size()-2); return s; }
std::string fmtTokens(long n){
  char b[24];
  if(n>=1000000){ return num1(n/1e6)+"M"; }
  if(n>=1000){ return num1(n/1e3)+"K"; }
  snprintf(b,sizeof b,"%ld",n); return b;
}
double weeklyBarFraction(bool limitAvailable, int weeklyPct,
                         long weeklyTokens, long maxTokens){
  double fraction;
  if(limitAvailable){
    fraction=weeklyPct/100.0;
  } else {
    if(maxTokens<=0) maxTokens=DEFAULT_WEEKLY_BAR_MAX_TOKENS;
    fraction=weeklyTokens/(double)maxTokens;
  }
  if(fraction<0) return 0;
  if(fraction>1) return 1;
  return fraction;
}
std::string fmtCountdown(long s){
  if(s<=0) return "ahora";
  long d=s/86400, h=(s%86400)/3600, m=(s%3600)/60;
  char b[24];
  if(d>0){ snprintf(b,sizeof b,"%ldd %ldh",d,h); return b; }
  if(h>0){ snprintf(b,sizeof b,"%ldh %ldm",h,m); return b; }
  if(s>=60){ snprintf(b,sizeof b,"%ldm",m); return b; }
  snprintf(b,sizeof b,"%lds",s); return b;
}
std::string fmtResetLabel(ResetPeriod period, bool hasEndsAt, long secondsRemaining){
  const char* periodLabel = period==ResetPeriod::Weekly? "semana" :
    (period==ResetPeriod::Daily? "diario" : "bloque");
  return std::string("Reset ")+periodLabel+" "+(hasEndsAt? fmtCountdown(secondsRemaining) : "—");
}
ResetCountdownLabels fmtResetCountdownLabels(bool dailyAvailable,
                                              long dailySecondsRemaining,
                                              bool weeklyAvailable,
                                              long weeklySecondsRemaining){
  return {
    fmtResetLabel(ResetPeriod::Daily, dailyAvailable, dailySecondsRemaining),
    fmtResetLabel(ResetPeriod::Weekly, weeklyAvailable, weeklySecondsRemaining)
  };
}
long parseIsoUtc(const std::string& iso){
  int Y,M,D,h,m,s;
  if(sscanf(iso.c_str(),"%d-%d-%dT%d:%d:%d",&Y,&M,&D,&h,&m,&s)!=6) return 0;
  // días desde epoch (algoritmo days_from_civil); sin timegm porque newlib del ESP32 no lo trae
  long y=Y - (M<=2);
  long era=(y>=0? y : y-399)/400;
  long yoe=y-era*400;
  long doy=(153*(M+(M>2? -3: 9))+2)/5 + D-1;
  long doe=yoe*365 + yoe/4 - yoe/100 + doy;
  long days=era*146097 + doe - 719468;
  return days*86400L + h*3600L + m*60L + s;
}
std::string fmtAgo(long s){
  char b[24];
  if(s<60){ snprintf(b,sizeof b,"hace %ld s",s); return b; }
  if(s<3600){ snprintf(b,sizeof b,"hace %ld min",s/60); return b; }
  if(s<86400){ snprintf(b,sizeof b,"hace %ld h",s/3600); return b; }
  snprintf(b,sizeof b,"hace %ld d",s/86400); return b;
}

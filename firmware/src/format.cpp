#include "format.h"
#include <cstdio>
static std::string num1(double v){ char b[16]; snprintf(b,sizeof b,"%.1f",v); std::string s=b; if(s.size()>2&&s.substr(s.size()-2)==".0") s=s.substr(0,s.size()-2); return s; }
std::string fmtTokens(long n){
  char b[24];
  if(n>=1000000){ return num1(n/1e6)+"M"; }
  if(n>=1000){ return num1(n/1e3)+"K"; }
  snprintf(b,sizeof b,"%ld",n); return b;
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
std::string fmtAgo(long s){
  char b[24];
  if(s<60){ snprintf(b,sizeof b,"hace %ld s",s); return b; }
  if(s<3600){ snprintf(b,sizeof b,"hace %ld min",s/60); return b; }
  if(s<86400){ snprintf(b,sizeof b,"hace %ld h",s/3600); return b; }
  snprintf(b,sizeof b,"hace %ld d",s/86400); return b;
}

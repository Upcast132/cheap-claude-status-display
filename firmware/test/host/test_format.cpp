#include "framework.h"
#include "format.h"
int main(){
  CHECK(fmtTokens(950) == "950");
  CHECK(fmtTokens(12300) == "12.3K");
  CHECK(fmtTokens(1200000) == "1.2M");
  CHECK(fmtCountdown(3*3600+ 5*60) == "3h 5m");
  CHECK(fmtCountdown((3*24+4)*3600) == "3d 4h");
  CHECK(fmtCountdown(45) == "45s");
  CHECK(fmtCountdown(-10) == "ahora");
  CHECK(fmtAgo(30) == "hace 30 s");
  CHECK(fmtAgo(125) == "hace 2 min");
  CHECK(fmtAgo(7200) == "hace 2 h");
  RUN_DONE();
}

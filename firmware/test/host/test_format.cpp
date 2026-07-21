#include "framework.h"
#include "format.h"
int main(){
  CHECK(fmtTokens(950) == "950");
  CHECK(fmtTokens(12300) == "12.3K");
  CHECK(fmtTokens(1200000) == "1.2M");
  // La barra semanal prioriza el porcentaje oficial. Si no existe, usa una
  // escala de tokens para que avance y vuelva a cero con el acumulado semanal.
  CHECK(weeklyBarFraction(true, 63, 25000000L, 100000000L) > 0.629);
  CHECK(weeklyBarFraction(true, 63, 25000000L, 100000000L) < 0.631);
  CHECK(weeklyBarFraction(true, -10, 25000000L, 100000000L) == 0.0);
  CHECK(weeklyBarFraction(true, 120, 25000000L, 100000000L) == 1.0);
  CHECK(weeklyBarFraction(false, 0, 0L, 100000000L) == 0.0);
  CHECK(weeklyBarFraction(false, 0, 25000000L, 100000000L) == 0.25);
  CHECK(weeklyBarFraction(false, 0, 125000000L, 100000000L) == 1.0);
  CHECK(weeklyBarFraction(false, 0, 50000000L, 0L) == 0.5);
  CHECK(weeklyBarFraction(false, 0, -1L, 100000000L) == 0.0);
  CHECK(fmtCountdown(3*3600+ 5*60) == "3h 5m");
  CHECK(fmtCountdown((3*24+4)*3600) == "3d 4h");
  CHECK(fmtCountdown(45) == "45s");
  CHECK(fmtCountdown(-10) == "ahora");
  CHECK(fmtResetLabel(ResetPeriod::Block5h, true, 4*3600+45*60) == "Reset bloque 4h 45m");
  CHECK(fmtResetLabel(ResetPeriod::Weekly, true, (3*24+4)*3600) == "Reset semana 3d 4h");
  CHECK(fmtResetLabel(ResetPeriod::Block5h, false, 0) == "Reset bloque —");
  CHECK(fmtResetLabel(ResetPeriod::Block5h, true, -10) == "Reset bloque ahora");
  ResetCountdownLabels resets = fmtResetCountdownLabels(
    true, 12*60, true, (3*24+4)*3600);
  CHECK_EQ(resets.daily, "Reset diario 12m");
  CHECK_EQ(resets.weekly, "Reset semana 3d 4h");
  resets = fmtResetCountdownLabels(false, 0, true, 45*60);
  CHECK_EQ(resets.daily, "Reset diario —");
  CHECK_EQ(resets.weekly, "Reset semana 45m");
  resets = fmtResetCountdownLabels(true, -1, false, 0);
  CHECK_EQ(resets.daily, "Reset diario ahora");
  CHECK_EQ(resets.weekly, "Reset semana —");
  CHECK(fmtAgo(30) == "hace 30 s");
  CHECK(fmtAgo(125) == "hace 2 min");
  CHECK(fmtAgo(7200) == "hace 2 h");
  // parseIsoUtc: ISO-8601 UTC → epoch (esperados calculados con Python)
  CHECK_EQ(parseIsoUtc("2026-06-14T15:00:00Z"), 1781449200L);
  CHECK_EQ(parseIsoUtc("2026-06-14T13:00:00.000Z"), 1781442000L);   // con milisegundos (Node toISOString)
  CHECK_EQ(parseIsoUtc("1970-01-01T00:00:00Z"), 0L);
  CHECK_EQ(parseIsoUtc("2000-02-29T12:30:45Z"), 951827445L);        // bisiesto
  CHECK_EQ(parseIsoUtc(""), 0L);
  CHECK_EQ(parseIsoUtc("no-es-fecha"), 0L);
  RUN_DONE();
}

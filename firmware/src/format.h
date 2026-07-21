#pragma once
#include <string>
enum class ResetPeriod { Block5h, Daily, Weekly };
struct ResetCountdownLabels {
  std::string daily;
  std::string weekly;
};
constexpr long DEFAULT_WEEKLY_BAR_MAX_TOKENS = 100000000L;
std::string fmtTokens(long n);
// Prioriza el porcentaje oficial; sin él, escala los tokens semanales contra
// maxTokens para que la barra avance y se reinicie junto al acumulado.
double weeklyBarFraction(bool limitAvailable, int weeklyPct,
                         long weeklyTokens, long maxTokens);
std::string fmtCountdown(long secs);   // segundos restantes
std::string fmtResetLabel(ResetPeriod period, bool hasEndsAt, long secondsRemaining);
ResetCountdownLabels fmtResetCountdownLabels(bool dailyAvailable,
                                              long dailySecondsRemaining,
                                              bool weeklyAvailable,
                                              long weeklySecondsRemaining);
std::string fmtAgo(long secs);         // segundos transcurridos
long parseIsoUtc(const std::string& iso); // "YYYY-MM-DDTHH:MM:SS[.mmm]Z" → epoch; 0 si inválido

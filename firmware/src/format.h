#pragma once
#include <string>
enum class ResetPeriod { Block5h, Weekly };
std::string fmtTokens(long n);
std::string fmtCountdown(long secs);   // segundos restantes
std::string fmtResetLabel(ResetPeriod period, bool hasEndsAt, long secondsRemaining);
std::string fmtAgo(long secs);         // segundos transcurridos
long parseIsoUtc(const std::string& iso); // "YYYY-MM-DDTHH:MM:SS[.mmm]Z" → epoch; 0 si inválido

#pragma once
#include <string>
std::string fmtTokens(long n);
std::string fmtCountdown(long secs);   // segundos restantes
std::string fmtAgo(long secs);         // segundos transcurridos
long parseIsoUtc(const std::string& iso); // "YYYY-MM-DDTHH:MM:SS[.mmm]Z" → epoch; 0 si inválido

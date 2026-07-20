#pragma once
// Reloj: NTP cuando hay internet; sin sync devuelve 0 (el caller decide fallback).
void ntpBegin(const char* tz);   // tz en formato POSIX, p.ej. "<-03>3" (Argentina)
long nowEpoch();                 // epoch actual, o 0 si nunca sincronizó

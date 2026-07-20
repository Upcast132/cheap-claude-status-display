#pragma once
// Acceso a LittleFS (solo hardware; los assets y config viven ahí).
bool storeBegin();   // monta LittleFS; false si falla el mount

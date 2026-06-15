// Módulo OFICIAL best-effort, AISLADO. Objetivo: si Claude expone el % de
// límite/reset semanal, devolverlo; si no, degradar a { available:false } sin
// romper nada. v1 no asume ningún endpoint no documentado.
//
// EXTENSIÓN: cuando descubras dónde Claude Code persiste el límite semanal
// (archivo local o endpoint con tu login en la PC), implementá `read()` para
// devolver { available:true, weekly_pct, weekly_reset_at }. Mantenelo en la PC.
export async function getOfficial({ read = readDefault } = {}) {
  try {
    const r = await read();
    return r && r.available ? r : { available: false };
  } catch {
    return { available: false };
  }
}

async function readDefault() {
  // Sin fuente estable y documentada todavía → no disponible por diseño.
  return { available: false };
}

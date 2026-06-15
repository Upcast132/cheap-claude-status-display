# CYD Claude Bridge

Sirve `GET /data.json` (uso de Claude Code vía ccusage) en tu LAN para el CYD ESP32.
Todo local: tu login y tus logs nunca salen de la PC.

## Requisitos
- Node v18+ (probado en v26). `npx ccusage@latest daily --json` debe funcionar.

## Uso
    cd ~/cyd-claude-monitor/bridge
    npm install
    npm start        # http://<tu-ip>:8787/data.json  (mDNS: claude-bridge.local)

Variables: `PORT` (8787), `POLL_SECONDS` (60), `TOKEN` (opcional → leer con `?k=TOKEN`).

> Nota: la primera respuesta tarda ~30-40s (la primera corrida de `ccusage` vía npx). Después responde al instante desde la caché.

## Como servicio (Arch, systemd --user)
    mkdir -p ~/.config/systemd/user
    cp systemd/cyd-claude-bridge.service ~/.config/systemd/user/
    systemctl --user daemon-reload
    systemctl --user enable --now cyd-claude-bridge
    loginctl enable-linger "$USER"   # que corra sin sesión abierta

## Módulo oficial best-effort
`src/official.js` devuelve `{available:false}` por defecto (el reset semanal/% no
tiene fuente pública estable). El widget de reset cae al bloque de 5h (real y local).
Si descubrís dónde Claude Code persiste el límite semanal, implementá `read()` ahí
(mantenelo en la PC) y el `data.json` completará `reset.weekly` y `limit` solos.

## Reconciliar fixtures con tu versión de ccusage
Si cambian los nombres de campo, regenerá:
    npx ccusage@latest daily --json   > test/fixtures/daily.json
    npx ccusage@latest blocks --json  > test/fixtures/blocks.json
    npx ccusage@latest session --json > test/fixtures/session.json
y ajustá el mapeo en `src/ccusage.js`. Corré `npm test`.

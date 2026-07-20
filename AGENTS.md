# Repository Guidelines

## Project Structure & Module Organization

This repository contains two cooperating components:

- `bridge/`: Node.js 18+ ESM service that runs `ccusage`, aggregates results, and serves `GET /data.json` over the LAN. Source lives in `bridge/src/`; tests and realistic `ccusage` fixtures are in `bridge/test/`.
- `firmware/`: Arduino ESP32 sketch for the CYD display. Portable business logic is in `firmware/src/` and host tests are in `firmware/test/host/`; hardware-specific code remains in `firmware/firmware.ino` and `display.*`.
- `docs/superpowers/`: design specifications and implementation plans. Keep behavior aligned with these documents.

The central design constraint is local-only operation: Claude credentials and raw logs stay on the computer; the device receives derived values only.

## Build, Test, and Development Commands

From `bridge/`:

```bash
npm install                    # Install dependencies
npm test                       # Run all Node tests
node --test test/aggregate.test.js  # Run one test file
npm start                      # Start the bridge on port 8787
```

For firmware logic without hardware:

```bash
firmware/test/host/run.sh     # Compile and run every host test
```

For a physical board, use `arduino-cli compile` and `arduino-cli upload` with the ESP32 board FQBN and the appropriate serial port.

## Coding Style & Naming Conventions

Use two-space indentation in JavaScript and conventional modern ESM syntax. Use C++17-compatible, portable logic in `firmware/src/`; avoid Arduino or hardware dependencies there. Identifiers and code strings are English, while documentation, comments, logs, and test messages are Spanish. Use descriptive lowercase module filenames and `test_<module>.cpp` for firmware host tests.

## Testing Guidelines

Bridge tests use Node’s built-in `node:test` runner and live beside the code in `bridge/test/`. Update fixtures only when `ccusage` output changes, then adjust `src/ccusage.js` and rerun the full suite. Every new portable firmware behavior should include a matching host test; preserve the existing `CHECK`, `CHECK_EQ`, and `RUN_DONE` style.

## Commit & Pull Request Guidelines

Use Conventional Commits with a component scope, for example `feat(fw): ...` or `fix(bridge): ...`. Add `(host-tested)` to firmware logic commits when applicable. Pull requests should explain the behavior change, identify bridge versus firmware impact, report the commands/tests run, and include hardware photos or serial output when display behavior changes. Keep unrelated work out of the PR.

## Security & Configuration Tips

Keep `TOKEN` and local Claude data out of commits. The bridge is intended for a trusted LAN; if `TOKEN` is configured, test authenticated and unauthenticated requests. Do not add cloud uploads, public endpoints, or code that exposes raw Claude logs.

# Repository Guidelines

## Project Structure & Modules
- Root Arduino sketch: `mangren.ino` (ESP32/ESP32‑CAM).
- Core modules (C++): `async_manager.*`, `camera.*`, `photo_processor.*`, `psram_manager.*`, `baidu.*`, `qwen.*`, `tts.*`.
- Web assets: `index.html`, `css/style.css` (served by device or used for demos).
- Docs: `README.md`, `QUICK_START_GUIDE.md`, `REFACTORING_SUMMARY.md`.
- Backups: `backup/` (do not modify); Local tools: `.claude/`, `.trae/`.

## Build, Flash, and Dev
- Install toolchain: `arduino-cli core install esp32:esp32`
- Install libs (examples): `arduino-cli lib install ArduinoJson`
- Compile: `arduino-cli compile --fqbn esp32:esp32:esp32cam .`
- Flash: `arduino-cli upload -p COM3 --fqbn esp32:esp32:esp32cam .` (adjust `COM` and FQBN to your board; use `arduino-cli board list`).
- Serial monitor: `arduino-cli monitor -p COM3 -c baudrate=115200`

## Coding Style & Naming
- Language: Arduino C++ (ESP32). Indent 2 spaces, no tabs.
- Files: `snake_case` for filenames (`camera_pins.h`), headers mirror sources.
- Types/classes: `PascalCase` (e.g., `AsyncManager`). Methods/vars: `camelCase`.
- Constants/macros: `UPPER_SNAKE_CASE`. Prefer `constexpr` over macros when possible.
- Keep modules single‑purpose; avoid long `.ino` files—put logic in `.cpp/.h`.

## Testing Guidelines
- Baseline: compile cleanly with `--warnings all` and no new warnings.
- Smoke tests: boot device, open serial at 115200, verify camera init, PSRAM status, and task scheduler logs.
- Optional: add lightweight unit tests with AUnit/ArduinoCI if introducing complex logic.

## Commit & Pull Requests
- Use Conventional Commits: `feat:`, `fix:`, `refactor:`, `chore:`, `docs:`.
- Commits: small, scoped, imperative mood; reference issues (`#123`).
- PRs: include purpose, key changes, screenshots/serial logs, and testing notes (board, FQBN, baud, steps). Request review for changes touching hardware or timing.

## Security & Configuration
- Never commit secrets/API keys. Store Wi‑Fi or tokens in `secrets.h` (git‑ignored) and include sample `secrets.example.h` when needed.
- Document required pins/boards in code comments near `camera_pins.h` and in the PR.

## Agent‑Specific Notes
- Keep edits within module boundaries; follow naming and 2‑space indent.
- Do not modify `backup/` or generated binaries. Favor minimal diffs and clear logs.

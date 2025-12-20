# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

This is a **Visual Assistant System for the Blind** (盲人视觉辅助系统) built on the XIAO ESP32S3 Sense development board. The system captures photos via button press, performs speech recognition (Baidu API), sends images to QWEN AI for analysis, and outputs results via TTS.

## Build & Flash Commands

```bash
# Install ESP32 toolchain
arduino-cli core install esp32:esp32

# Install required libraries
arduino-cli lib install ArduinoJson
arduino-cli lib install UTF8ToGB2312

# List connected boards to find correct COM port and FQBN
arduino-cli board list

# Compile (adjust FQBN for your board)
arduino-cli compile --fqbn esp32:esp32:esp32cam .

# Upload (adjust COM port)
arduino-cli upload -p COM3 --fqbn esp32:esp32:esp32cam .

# Serial monitor
arduino-cli monitor -p COM3 -c baudrate=115200

# Compile with all warnings (for testing)
arduino-cli compile --fqbn esp32:esp32:esp32cam --warnings all .
```

## Architecture

```
mangren.ino              # Main controller: WiFi, button handling, system orchestration
├── psram_manager.cpp/h  # PSRAM memory management (6MB work buffer: 4MB BASE64 + 2MB JSON)
├── photo_processor.cpp/h # Core processing: capture → BASE64 → QWEN API → result
├── camera.cpp/h         # OV2640 camera init, photo capture, SD card storage
├── baidu.cpp/h          # I2S audio capture (16kHz PDM), Baidu speech recognition
├── tts.cpp/h            # Text-to-speech via SoftwareSerial (UTF-8 → GB2312)
├── qwen.cpp/h           # QWEN vision API (legacy, integrated into photo_processor)
└── async_manager.cpp/h  # Async task management (legacy, replaced by synchronous flow)
```

### Key Data Flow
1. Button press triggers system
2. Speech recording via I2S PDM microphone → Baidu API for speech-to-text
3. Photo capture → BASE64 encode directly in PSRAM → QWEN API with speech question
4. QWEN response → TTS module converts UTF-8 to GB2312 → SoftwareSerial output

### Memory Strategy
- All large buffers allocated in PSRAM via `SimplePSRAM` class (6MB total)
- Fixed memory layout: 4MB BASE64 area + 2MB JSON area
- Zero heap allocation for BASE64/JSON operations
- Camera frame buffer resides in PSRAM (`CAMERA_FB_IN_PSRAM`)

## Coding Conventions

- **Indent**: 2 spaces, no tabs
- **Files**: `snake_case.cpp/h`
- **Classes**: `PascalCase` (e.g., `PhotoProcessor`, `SimplePSRAM`)
- **Functions/vars**: `camelCase` for class methods, `snake_case` for C-style functions
- **Constants/macros**: `UPPER_SNAKE_CASE`
- **Module prefixes**: `camera_`, `speech_`, `tts_`, `doubao_`

## Hardware Pins

| Component | Pin |
|-----------|-----|
| Button Signal | D5 |
| Button Power | D6 |
| TTS RX | D1 |
| TTS TX | D2 |
| I2S WS (mic) | GPIO 42 |
| I2S Data (mic) | GPIO 41 |
| SD Card CS | GPIO 21 |

## Serial Commands (Runtime)

- `list` / `ls` - List SD card files
- `clean` / `cleanup` - Remove backup files older than 1 hour
- `status` - Print system status (PSRAM, camera, WiFi)
- `help` - Show available commands

## API Configuration

WiFi and API keys are defined in `mangren.ino` and `photo_processor.cpp`. Never commit real credentials; use `secrets.h` pattern (git-ignored) if needed.

## Testing

- Compile with `--warnings all` and ensure no new warnings
- Boot device, verify serial output shows camera/PSRAM/WiFi init success
- Button press should trigger full pipeline: speech → photo → analysis → TTS

## Commit Style

Use Conventional Commits: `feat:`, `fix:`, `refactor:`, `chore:`, `docs:`

## Agent Notes

- Keep edits within module boundaries; follow naming and 2-space indent
- Do not modify `backup/` directory or generated binaries
- Favor minimal diffs and clear serial debug logs

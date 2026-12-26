# AGENTS.md

## Project
- PlatformIO + ESP-IDF (not Arduino) learning project for LilyGO T-Display-S3 (`board = lilygo-t-display-s3`, ESP32-S3). Source of truth: `platformio.ini` (`default_envs = lilygo-t-display-s3`, monitor `115200`, filter `esp32_exception_decoder`).
- No README, no CI, no lint/formatter config, and no automated tests beyond the empty `test/` scaffold.

## Commands (run from repo root)
- Build: `pio run`
- Build + upload: `pio run -t upload`
- Serial monitor: `pio device monitor` (or `pio run -t monitor`)
- Build/upload/monitor: `pio run -t upload -t monitor`
- Clean: `pio run -t clean`
- ESP-IDF menuconfig (sdkconfig): `pio run -t menuconfig`
- Target env explicitly (matches default): `-e lilygo-t-display-s3`

## Code layout / entrypoints
- Real entrypoint: `app_main()` in `src/main.c` (runs under FreeRTOS after ESP-IDF boot).
- `src/CMakeLists.txt` registers sources via `FILE(GLOB_RECURSE ... src/*.*)`; new `.c` files under `src/` are picked up automatically, but deletions/renames require a clean reconfigure (`pio run -t clean` / rebuild).
- Tasks live in `src/tasks/` (e.g. `testOneTask`, `testTwoTask`) and are created from `app_main` with `xTaskCreate`.

## Project-specific gotchas (current state)
- `include/testOneTask.h` and `include/testTwoTask.h` currently contain full function definitions and a `static TAG`, with malformed include guards (`#define` only, no `#ifndef`/`#endif`). `main.c` includes these headers while `src/tasks/*.c` also define the same symbols — a real duplicate-definition/linking hazard. Do not assume headers are declarations-only; preserve/resolve carefully when editing.
- UART0 is installed in `setup_drivers()` and bound to VFS (`uart_driver_install` + `uart_vfs_dev_use_driver`), so stdio (`printf`/`scanf`/`fgets`) uses the USB-serial console; blocking reads block only the calling task, not the MCU.
- `sdkconfig.lilygo-t-display-s3` is project config; `.vscode/c_cpp_properties.json` and `.pio/` are generated — do not hand-edit.

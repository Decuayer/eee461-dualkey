# DualKey — Two-Factor RFID + PIN Door Access Controller (STM32F103)

EEE 461 Embedded System Design — individual course project (Fall 2026)
Author: Demir Cücü

DualKey is a stand-alone door access controller. A user must show an authorised
13.56 MHz MIFARE card (MFRC522, SPI) **and** type a 4-digit PIN on a 4×4 keypad.
When both are correct, an SG90 servo bolt is unlocked and relocked automatically.
Feedback is given on an SSD1306 OLED (I2C), a buzzer and two LEDs; all events are
logged to a PC over UART (115200 8N1).

## Hardware
- MCU: STM32F103C8T6 "Blue Pill" (Cortex-M3, 72 MHz), ST-LINK/V2 over SWD
- MFRC522 RFID reader, 4×4 membrane keypad, SSD1306 0.96" OLED
- SG90 servo (bolt), passive buzzer, red/green LEDs, MC-38 reed switch, exit button
- CP2102 USB–UART for the PC logger

## Software
- C (C11), STM32CubeIDE / CubeMX; HAL only for clock and SPI/I2C/USART init
- Register-level code for timers, EXTI, ADC, IWDG, CRC and flash
- Interrupt-driven super-loop with event queue and access state machine
- Simulation: Wokwi (VS Code extension)

## Repository layout
```
firmware/     CMake firmware (source of truth): Core/ (HAL clock + bus init), bsp/
              (register-level), devices/ (own drivers), app/ (pure C), ports/,
              Drivers/ (vendored ST CMSIS + HAL, pinned versions in CLAUDE.md)
sim/          Wokwi files (diagram.json, wokwi.toml, scenarios/)
scripts/      run_all_sim.sh (all Wokwi scenarios in one go)
tools/logger/ Python UART logger (pyserial)
tests/host/   PC unit tests for app/ (assert-style, ASan/UBSan)
docs/         Proposal, STATUS, protocol, test log, bench plan; LaTeX drafts in report/ and
              slides/ (`latexmk -pdf`), shared figures in figures/
```

## Build
Needs the Arm GNU toolchain (`arm-none-eabi-gcc` on PATH), CMake >= 3.22 and Ninja.
```
cd firmware
cmake --preset hw-debug && cmake --build --preset hw-debug    # or hw-release, sim
```
Outputs `firmware/build/<preset>/dualkey.{elf,bin,hex,map}`; the build fails on any
warning in own code or if flash > 48 KB / RAM > 16 KB (NFR-9).

Host tests: `cmake -S tests/host -B build/host -G Ninja && cmake --build build/host && ctest --test-dir build/host`.
Rules: `bash tools/check_rules.sh`. Logger tests: `python3 -m pytest tools/logger/tests`.

Simulation: `scripts/run_all_sim.sh` builds both simulator images and runs every Wokwi scenario
(needs `wokwi-cli` and `WOKWI_CLI_TOKEN`); `--resume` continues after a quota stop, `--vscode`
prepares the same scenarios as step lists for the Wokwi VS Code extension.

## Milestones
| Tag  | Date       | Content                      |
|------|------------|------------------------------|
| v0.1 | 06.12.2026 | Peripheral bring-up          |
| v0.5 | 20.12.2026 | Integrated prototype         |
| v1.0 | 27.12.2026 | Demo version, all tests run  |

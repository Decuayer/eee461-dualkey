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

## Repository layout (planned)
```
firmware/     STM32CubeIDE project (Core/, Drivers/)
sim/          Wokwi files (diagram.json, wokwi.toml)
tools/logger/ Python UART logger (pyserial)
tests/        PC unit tests and test log
docs/         Proposal, schematic, report
```

## Milestones
| Tag  | Date       | Content                      |
|------|------------|------------------------------|
| v0.1 | 06.12.2026 | Peripheral bring-up          |
| v0.5 | 20.12.2026 | Integrated prototype         |
| v1.0 | 27.12.2026 | Demo version, all tests run  |

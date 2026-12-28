<h1 align="center">DualKey</h1>
<p align="center"><b>Two-factor door access controller on an STM32F103: an RFID card <i>and</i> a PIN open the bolt.</b></p>

<p align="center">
  <a href="https://github.com/Decuayer/eee461-dualkey/actions/workflows/ci.yml"><img src="https://github.com/Decuayer/eee461-dualkey/actions/workflows/ci.yml/badge.svg?branch=main" alt="CI status"></a>
  <img src="https://img.shields.io/badge/MCU-STM32F103C8T6-03234B" alt="MCU: STM32F103C8T6">
  <img src="https://img.shields.io/badge/C11-no%20RTOS%2C%20no%20malloc-555555" alt="C11, no RTOS, no malloc">
  <img src="https://img.shields.io/badge/flash-26.2%20of%2048%20KB-2e7d32" alt="Flash: 26.2 of 48 KB">
</p>

<p align="center"><img src="docs/figures/prototype.jpg" width="820" alt="DualKey prototype on two breadboards with card reader, OLED, servo, keypad, door sensor, programmer and USB-UART adapter"></p>
<p align="center"><sub>The working prototype. The OLED shows READY and the measured 5 V supply; the red LED means the bolt is locked.</sub></p>

<p align="center"><a href="https://drive.google.com/file/d/10YlEML4Hqw6KPZCRVLDyT4yeMbN-eMB5/view?usp=sharing"><b>▶ Watch the demo video</b></a></p>

Individual project for **EEE 461 Embedded System Design**, Fall 2026, by **Demir Cücü**.

| Final report | Presentation |
|:---:|:---:|
| [<img src="docs/figures/readme/report-cover.png" height="300" alt="First page of the final report">](docs/report/EEE461_Report_Cucu.pdf) | [<img src="docs/figures/readme/slides-cover.png" height="230" alt="Title slide of the presentation">](docs/slides/EEE461_Slides_Cucu.pdf) |
| [EEE461_Report_Cucu.pdf](docs/report/EEE461_Report_Cucu.pdf) | [EEE461_Slides_Cucu.pdf](docs/slides/EEE461_Slides_Cucu.pdf) |

**Contents:** [What it does](#what-it-does) · [Results](#results) · [Hardware](#hardware) · [Firmware](#firmware) · [Build and flash](#build-and-flash) · [PC logger](#pc-logger) · [Tests](#tests) · [Repository layout](#repository-layout) · [Documentation](#documentation) · [License](#license)

## What it does

- **Opens only for a pair.** A registered 13.56 MHz MIFARE card and its own 4-digit PIN are both needed.
- **Relocks by itself** 5 s after the door closes. An alarm sounds if the door stays open for 15 s.
- **Locks out** for 30 s after three wrong PINs. The exit button still opens the door in every state.
- **Hides the PIN.** The display shows only `*`, the log never contains a PIN, and only a salted hash is stored.
- **Keeps up to 20 users** in flash through power loss. A master card adds and deletes them at the keypad.
- **Logs every event** to a PC over UART, each frame protected by a CRC-8.
- **Recovers from a hang** with the hardware watchdog, and starts with the bolt locked.

## Results

Measured on the real board. Raw logs are in [`docs/evidence/bench-logs/`](docs/evidence/bench-logs/).

| What | Target | Measured |
|---|---|---|
| UART frames with a valid CRC-8 | 100 % | **787 of 787** |
| Keypad, 16 keys × 10 presses | no missed or double keys | **160 of 160**, at about 2.3 keys/s |
| Card read time | < 200 ms | **2.91 ms and 3.85 ms** (2 reads) |
| Relock after the door closes | 5.0 s ± 0.1 s | **5.000 s** (4 of 4) |
| Lockout after three wrong PINs | 30 s ± 0.5 s | **30.000 s** |
| Door-open alarm | after 15 s | **15.000 s** (2 of 2) |
| Restart after a forced hang | < 2 s | **1.06 s** |
| Memory (debug build) | < 48 KB flash, < 16 KB RAM | **26,176 B and 7,824 B** |

**Limits.** Supply current and unlock latency were not measured, because no multimeter or logic analyzer was available. The [calculated worst case](docs/architecture.md#5-worst-case-latency-calculated) is 86 ms from the PIN and 56 ms from the exit button to the unlock pulse (limits 100 ms and 60 ms). The door model was not built, and the parts cost 1711.95 TL against a limit of 1500 TL. The [test log](docs/test-log.md) gives the verdict for every planned test.

> [!WARNING]
> DualKey is a course prototype, not a security product. MIFARE UIDs can be cloned, and a 4-digit PIN can be found by brute force from a flash dump.

## Hardware

<p align="center"><img src="docs/figures/readme/block.png" width="780" alt="Block diagram: STM32F103 with all peripherals, interfaces and pins"></p>

The full circuit is in the [schematic](docs/figures/schematic.pdf), and all part prices are in the [cost list](docs/evidence/cost.md).

### Pin map

| Part | Peripheral | Pins |
|---|---|---|
| MFRC522 card reader | SPI1, 4.5 Mbit/s | PA4 NSS, PA5 SCK, PA6 MISO, PA7 MOSI, PB0 RST |
| SSD1306 OLED, 128×64 | I2C1, 400 kHz, address 0x3C | PB6 SCL, PB7 SDA |
| 4×4 keypad | GPIO | PB12–PB15 rows, PB8–PB11 columns |
| SG90 servo (bolt) | TIM1_CH1, 50 Hz | PA8, open-drain, 4.7 kΩ to 5 V |
| Passive buzzer | TIM2_CH3 | PA2, through 1 kΩ and a BC337, 1N4148 across the buzzer |
| Exit button | EXTI0 | PA0 |
| Door sensor (MC-38) | EXTI1 | PA1 |
| 5 V monitor | ADC1_IN9 | PB1, 10 kΩ / 10 kΩ divider |
| CP2102 to the PC | USART1, 115200 8N1 | PA9 TX, PA10 RX |
| LEDs | GPIO | PB4 red, PB5 green, PC13 heartbeat |
| ST-LINK V2 | SWD | PA13 SWDIO, PA14 SWCLK |

The reader and the OLED run from a separate AMS1117 3.3 V module. The servo and the buzzer use 5 V, with 470 µF next to the servo.

## Firmware

Interrupts only capture data and push events into a 32-entry queue. The main loop takes the events, runs the state machine and drives the outputs.

<p align="center"><img src="docs/figures/readme/fsm.png" width="760" alt="Access state machine with idle, PIN entry, unlocked, denied, lockout, door alarm and admin states"></p>

- **Own register-level code** for timers, EXTI, ADC, watchdog, CRC unit, flash and DMA. ST's HAL is used only for the clock and for SPI, I2C and UART transfers. A [script](tools/check_rules.sh) enforces this in CI.
- **Hardware-free application layer.** `firmware/app/` never touches a register, so the same code runs in the PC tests.
- **Power-safe user table.** Two flash pages are written in turn, each with a sequence number and a CRC-32, so one valid page always remains.

The design decisions and their reasons are in [architecture.md](docs/architecture.md).

## Build and flash

You need the Arm GNU toolchain (`arm-none-eabi-gcc` on the PATH), CMake 3.22 or newer, and Ninja.

```bash
cd firmware
cmake --preset hw-debug
cmake --build --preset hw-debug
st-flash write build/hw-debug/dualkey.bin 0x08000000
```

| Preset | Use |
|---|---|
| `hw-debug`, `hw-release` | The complete application |
| `hw-demo` | Checks each part during wiring |
| `hw-keylog` | Keypad test only. It sends key values, so never use it with real PINs |
| `sim`, `sim-demo` | Images for the Wokwi simulator |

The build stops on any warning in own code, or if the image exceeds 48 KB of flash or 16 KB of RAM.

**First start.** While the user table is empty, the first card becomes the master card. Show it and enter a new PIN twice.

## PC logger

```bash
cd tools/logger
python -m pip install -r requirements.txt
python dualkey_logger.py --list-ports
python dualkey_logger.py -p PORT -i
```

With `-i` you can type commands such as `CMD,LIST`. A frame looks like this:

```text
$EVT,82120,LOCKOUT,U01,START*CD
```

It holds the time since reset in ms, the event, the user, the result and the CRC-8. All events and commands are in [protocol.md](docs/protocol.md); more options are in the [logger README](tools/logger/README.md).

## Tests

```bash
# Host tests: 16 programs with address and undefined-behaviour sanitizers
cmake -S tests/host -B build/host -G Ninja
cmake --build build/host
ctest --test-dir build/host --output-on-failure

# Register-level rules, and the logger tests (these need pytest)
bash tools/check_rules.sh
python -m pytest tools/logger/tests -q
```

CI builds all six presets and runs these checks and cppcheck on every push. `scripts/run_all_sim.sh` runs the Wokwi scenarios; it needs `wokwi-cli` and a `WOKWI_CLI_TOKEN`.

## Repository layout

```text
firmware/
  app/          application logic in pure C: state machine, users, protocol
  bsp/          own register-level peripheral code
  devices/      own drivers: reader, OLED, keypad, servo, buzzer, LEDs
  ports/        interfaces between app/ and the hardware
  Core/         start-up, clock and bus initialisation
  Drivers/      ST and Arm code, unchanged, under its own licences
tests/host/     unit tests that run on the PC
sim/            Wokwi circuit and scenarios
tools/          PC logger, rule check, font generator
docs/           report, slides, figures, test evidence
```

## Documentation

| Document | Content |
|---|---|
| [Final report](docs/report/EEE461_Report_Cucu.pdf) and [slides](docs/slides/EEE461_Slides_Cucu.pdf) | What was built and how it performed |
| [Proposal](docs/proposal/EEE461_Proposal_Cucu.pdf) | Requirements FR-1 to FR-13 and NFR-1 to NFR-9, test plan |
| [Test log](docs/test-log.md) | Result and evidence for every test |
| [Bench record](docs/bringup/bench-bringup-handoff.md) | Assembly in 12 steps, with the logs of each step |
| [Architecture](docs/architecture.md) | Design decisions with reasons |
| [Protocol](docs/protocol.md) | UART frames, events and commands |
| [Status](docs/STATUS.md) | Project history and deviations from the proposal |

## License

DualKey's own code and documents are released under the [MIT License](LICENSE). The ST and Arm files in `firmware/Drivers/`, and three ST files in `firmware/Core/` and `firmware/startup/`, keep their own licences (BSD-3-Clause and Apache-2.0). See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

AI tools were used as assistants for firmware, tests and documents. The wiring and all bench tests were done by the author.

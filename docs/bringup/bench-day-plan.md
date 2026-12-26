# Bench day plan: Steps B, C and D in one session (about 2 h 15 min)

Order matters: each block uses only parts that the block before has proved. Write the measured values
into the checklists ([B](step-b-checklist.md), [C](step-c-checklist.md), [D](step-d-checklist.md));
a PASS needs a measured value.

## The evening before (no board needed)
1. Build all images once. A test pin choice stays in the CMake cache, so probe builds get their
   own folder:
   ```
   cd firmware
   for p in hw-demo hw-debug hw-keylog; do cmake --preset $p && cmake --build --preset $p; done
   cmake --preset hw-demo  -B build/probe-t7  -DDUALKEY_TESTPIN=T7  && cmake --build build/probe-t7
   cmake --preset hw-debug -B build/probe-t15 -DDUALKEY_TESTPIN=T15 && cmake --build build/probe-t15
   ```
2. Install STM32CubeProgrammer (or CubeIDE) and check that it starts.
3. `pip install pyserial`, find the CP2102 port, run the logger once against `fake_dualkey.py`.
4. Pack: board + spare, ST-LINK, CP2102, 2 MIFARE cards (marked **M** and **U**), magnet, logic
   analyzer (24 MHz, 8 channels) with clips and a 10 k resistor for PA8, multimeter, bench supply, paper with two dummy PINs.
5. Install PulseView and check that it finds the analyzer. Channels, sample rate and steps for T-3, T-5, T-12
   and T-15, and the serial fallback: [analyzer procedure](../test-procedures/T-03-05-12-15-analyzer.md).

## On the day
| Time | Block | Image | Do | Go on only if |
|---|---|---|---|---|
| 0:00 | 1. Power, no modules | – | Wiring check against the pin map in the [README](../../README.md#pin-map). 5 V and 3.3 V rails with the multimeter, no short. CP2102 TX is 3.3 V, all grounds joined | rails within ±5 % |
| 0:10 | 2. Flash + boot | hw-demo | B1, B2, B3, B4, B16 | banner, `BOOT`, `CRC unit OK` |
| 0:20 | 3. Servo first | hw-demo | Connect all 8 analyzer channels once. B6 **with the servo unplugged**, then plug it in: B7, B8, B9, B5 | pulses 600 / 1500 µs; no reset when the servo moves |
| 0:35 | 4. Door, sound, supply | hw-demo | B10, B11, B12, B13; start B14 and leave it running | B12 near 0 mA |
| 0:45 | 5. OLED and keypad | hw-demo | C1–C8 | 16 keys work, no digit on the OLED |
| 0:55 | 6. Reader | hw-demo | C10, C12, C13, C11 if a 7-byte card is there; C14; B15 | card M and card U both read |
| 1:05 | 7. Application, empty table | hw-debug | D1, D2, D4, then D3 | master and user U01 both still work after the power cycle |
| 1:15 | 8. Access | hw-debug | D5, D6, D7, D8 | never opens with a wrong PIN |
| 1:30 | 9. Door and UART | hw-debug | D9, D10, D11, D12; then D14, D15 | `BOOT,-,IWDG` after `HANG` |
| 1:40 | 10. Timing | hw-debug, probe-t15, probe-t7 | T-3 (10 s); then probe-t15: T-5, T-12 (20 presses), T-15 (10 grants); C9 (key → OLED) | – |
| 2:05 | 11. KEYLOG | hw-keylog | D16, dummy PINs only | – |
| 2:13 | 12. Close | hw-debug | **Flash hw-debug again**, check that the OLED title is `DUALKEY`, copy the log folders | – |

Left out on purpose, they need more time: T-1 full range series, T-4 50 attempts, T-9 20 power cycles,
T-16 current, T-19 100 cycles, D13, C15 (5 min, run it during a break).

## Rules
- Flash with *sector* erase. A full chip erase also deletes the user table (pages 62/63); D1 needs an
  empty table, so do **one** full erase just before block 7.
- Stop and write it down if: the board resets when the servo moves, B12 shows tens of mA, the
  regulator gets hot, or the bolt opens without a grant. Do not continue with block 7 before that is solved.
- Start a new logger run per block (`-n "block 3"`), so every value can be traced to a log.
- Short of time? Keep B1, B6–B8, B16, C1, C4, C5, C10, D1–D8, D12. The rest can wait for a second session.

## Send back
The filled checklists, the logger folders and one logic analyzer file per measured time (PA0→PA8,
PB3, PA8 widths). Open questions to look at: more than one `DOOR` frame per movement (D9), RC522 version
byte (C1), first servo pulse width (593.5 µs in the sim).

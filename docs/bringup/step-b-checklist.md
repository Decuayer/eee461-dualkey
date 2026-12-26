# Step B – hardware bring-up checklist (run by Demir on the bench)

Build: `cd firmware && cmake --preset hw-demo && cmake --build --preset hw-demo`
Flash `firmware/build/hw-demo/dualkey.elf` with ST-LINK (CubeIDE / CubeProgrammer).
Logger: `cd tools/logger && python3 dualkey_logger.py -p PORT -t T-3 -n "step B bring-up" -d 120`
Write every measured value into the "Measured" column and send it back; Claude does not mark PASS.

Filled in on 26.12.2026 from [bench-bringup-handoff.md](bench-bringup-handoff.md) and the logs in
`docs/evidence/bench-logs/` (folder names in backticks). No multimeter (DMM) and no logic analyzer (LA) was
available. Sim and host values are quoted only as such; they are not bench results.

| # | Check | How | Expected | Measured |
|---|---|---|---|---|
| B1 | Boot text + frame | logger | `DualKey fw 0.1.0 (hw)`, `$EVT,<t>,BOOT,-,POR*CC` after power-on, `PIN` after reset button; CRC ok | Read as expected: `DualKey fw 0.1.0 (hw)`, `$EVT,0,BOOT,-,PIN*4E`, CRC ok (`20261217-022316`); `BOOT,-,POR*64` after power-on (`20261217-035820`) |
| B2 | CRC unit self-test | logger | `CRC unit OK` | `CRC unit OK` at every logged hw-demo boot |
| B3 | Clock / UART | logger | no garbage characters (a wrong clock garbles 115200 baud) | No garbled characters; 787/787 frames CRC-8 valid over 17 runs |
| B4 | Heartbeat | eye | PC13 LED toggles every 0.5 s | PC13 blinks at 0.5 s (by eye) |
| B5 | T-3 tick | LA on PB3 | square wave, each level 10.0 ms ±0.1 ms (period 20.0 ms) | Not measured on bench (no LA). Sim: level 9.980–10.020 ms (taken before the TIM4 time fix) |
| B6 | Servo locked at boot (NFR-7, T-20) | LA on PA8, trigger on power-on | first pulse within 1 s of power, width 600 µs ±10 µs, period 20.0 ms, no shorter pulse before it; 5 V level (pull-up) | Bench, by eye only: servo goes to the locked position at power-on. Pulse width and first pulse: not measured on bench (no LA). Sim: first pulse at 20.6 ms, 600.0 µs (before the time fix) |
| B7 | Exit → unlock (T-12 path) | press exit button; LA on PA0 + PA8 | `$EVT,..,EXIT,-,OK`, pulse becomes 1500 µs ±10 µs, PA0 edge → first 1500 µs pulse < 60 ms; green LED on, red off; 2 short 2 kHz beeps | `EXIT,-,OK`, green on / red off, double beep, servo opens. Pulse width and PA0 → PA8 latency: not measured on bench (no LA). Sim: 1500.0 µs, 10.8 ms (before the time fix) |
| B8 | Relock | wait | `RELOCK,-,OK` 5.0 s after the press (bring-up rule), pulse back to 600 µs, red LED on | `RELOCK` 5000 ms after `EXIT` in every completed cycle, e.g. 30877 → 35877 ms (`20261217-024703`); pulse width not measured (no LA) |
| B9 | Exit bounce | press 10× quickly | one EXIT per press (no doubles closer than 30 ms) | Not recorded as a counted 10-press test. Sim: 11 presses → 11 `EXIT` (before the time fix) |
| B10 | Door reed | move magnet away / back | `DOOR,-,OPEN` / `DOOR,-,CLOSED`, last frame matches the real state | `DOOR,-,OPEN` / `CLOSED` follow the magnet and the last frame matches. 3–5 contact-bounce edges within about 1 ms on closing (no 100 nF on PA1) |
| B11 | Buzzer frequency (T-8 partial) | LA on PA2 during the grant beep | 2.000 kHz ±2 %, each burst 100 ms ±5 ms, 50 ms gap | Not measured on bench (no LA); double beep heard. Sim: 2.000–2.005 kHz, 100.0 ms bursts, 50.0 ms gap (before the time fix) |
| B12 | Buzzer idle current | DMM in series with the 5 V buzzer supply, idle | ≈ 0 mA (bare buzzer on a BC547, PA2 low = off). If tens of mA: transistor wired wrong or PA2 not low → unplug and check. Also write down the current during a tone: must stay < 100 mA (BC547 limit) | Not measured on bench (no DMM); current is not simulated either. Driver as built: BC337, 1 k base, 1N4148 flyback. Silent at idle, no heating |
| B13 | ADC (T-14 path) | bench supply 5.0 V then 4.5 V; logger | `5V 5.00V` ±0.05 V, `5V 4.50V` ±0.1 V; compare with DMM on the 5 V rail | 5.15–5.17 V over 238 readings (`20261217-030447`); 3.33 V with the divider on `+3V3_P` (`20261217-042926`). Not calibrated against a DMM. 4.5 V step not tested (no bench supply) |
| B14 | IWDG not tripping | leave running 2 min | no second BOOT frame | No IWDG reset: 153 s (`20261217-024703`), 241 s (`20261217-030447`) and 544 s (`20261223-023105`) without a BOOT frame |
| B15 | Debugger halt | pause in CubeIDE for 5 s, resume | no IWDG reset (DBG_IWDG_STOP) | Not tested on bench (no debugger session); IWDG is not simulated |
| B16 | Reset cause | press NRST / power-cycle | BOOT result `PIN` / `POR` | Both seen: `PIN` (`20261217-022316`), `POR` (`20261217-035820`) |

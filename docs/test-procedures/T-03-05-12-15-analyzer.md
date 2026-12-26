# T-3, T-5, T-12, T-15 with a 24 MHz 8-channel USB logic analyzer

**Instrument:** Saleae-type clone (fx2lafw driver), PulseView / sigrok.
**Requirements:** FR-2 (T-3), FR-4 (T-5), FR-11 and NFR-2 (T-12), NFR-1 (T-15).
Results go into `docs/test-log.md` from the measured values only.

## Setup
| Analyzer channel | Pin | Signal |
|---|---|---|
| D0 | PA0 | exit button, low = pressed |
| D1 | PA1 | door reed, low = closed |
| D2 | PA8 | servo PWM, **5 V level** |
| D3 | PB3 | test pin |
| D4 | PA2 | buzzer drive (BC337 base side, before the 1 k) |
| D5 | PB10 | keypad column 3 |
| D6 | PB15 | keypad row 4 (`#` = row 4, column 3) |
| D7 | PA9 | UART TX, decoder *UART* 115200 8N1 |

* Analyzer GND to board GND first.
* PA8 is pulled up to 5 V. Put 10 k in series with D2 unless the label of the analyzer allows 5 V inputs.
* Sample rate **2 MHz** for every capture: 0.5 µs resolution against a tolerance of ±10 µs, at least
  8 samples in the 5 µs keypad row pulse, and a low USB load. 24 MHz is not needed and can drop samples.
* Number of samples = 2 M × seconds (T-3: 20 M, T-5: 40 M).
* Evening before: check that PulseView finds the device (`sigrok-cli -d fx2lafw --scan` also works).
* Check the analyzer once on a known signal: UART bit on PA9 = 8.68 µs, or the 20.0 ms servo period. Both
  come from the board crystal, so this finds a wrong rate setting, not a small clock error.
* Keypad captures can reveal a PIN. Use dummy PINs only.
* Save each capture as `docs/evidence/T-xx/<image>_<commit>_<n>.sr` with a screenshot of the cursors.

## T-3: 10 ms tick (image hw-debug, PB3 = T3 probe)
1. Capture 10 s. Add the *Timing* decoder on D3.
2. Read min, max and mean time between edges over at least 500 edges.

Pass criterion: every level 10.0 ms ±1 % (9.9–10.1 ms). The period of the square wave is 20 ms.

## T-5: pulse widths and relock (image hw-debug or probe-t15)
1. Trigger on D0 falling, capture 20 s. Door closed. Press exit, open the door, close it after about 3 s.
2. Width of 10 pulses on D2 while locked and 10 while unlocked.
3. Relock time: **last** falling edge on D1 (door closed, after the bounce) → first 600 µs pulse on D2.

Pass criterion: 600 and 1500 µs, ±10 µs; relock 5.0 s ±0.1 s. The PWM period adds up to 20 ms to the relock time.

## T-12: exit button (image hw-debug or probe-t15)
1. Trigger on D0 falling, 25 % pre-trigger, capture 1 s.
2. Latency = first falling edge on D0 → rising edge of the first 1500 µs pulse on D2.
3. 20 presses, at least 2 in each state: IDLE, PIN_ENTRY, DENIED, LOCKOUT, ADMIN. Wait for the relock in between.
4. UNLOCKED and DOOR_ALARM: the bolt is already open, so there is no latency. Check that it stays open and that `EXIT,-,OK` is sent.

Pass criterion: always unlocks, every latency < 60 ms (calculated worst case: 56 ms).

## T-15: `#` to unlock pulse (image probe-t15)
1. Card, 4 digits. Start a 2 s capture with trigger on D3 rising and 25 % pre-trigger, then press `#`.
2. The first scan that sees the key: the first pulse where D5 is low together with D6.
3. t1 = this pulse → rising edge of the first 1500 µs pulse on D2. t2 = D3 high time (key accepted → CCR1 written).
4. Report **t1 + 10 ms**: the keypad is scanned every 10 ms, so the real press can be up to 10 ms before the first pulse.
5. 20 grants (10 on the first bench day).

Pass criterion: every t1 + 10 ms < 100 ms (calculated worst case: 86 ms). The second part, bolt open < 300 ms, needs the 240 fps video.

## Fallback without the analyzer: serial log
Use the `t_ms` field of the frames (MCU clock, 1 ms steps), not the PC time, which has USB delays.
The serial log cannot replace every measurement:

| Test | What the log gives | What stays open |
|---|---|---|
| T-3 | nothing direct. Video of the PC13 LED: it toggles every 50 ticks, so 120 toggles = 60.0 s ±0.6 s gives the **mean** tick | jitter of single ticks |
| T-5 | `RELOCK` − `DOOR,-,CLOSED` = 5000 ms ±100 ms | pulse widths |
| T-12 | `EXIT,-,OK` in every state shows that it unlocks | latency: the time of the press is not in the log |
| T-15 | hw-keylog image: `GRANT` − `KEY,-,KHASH` is the processing time in the main loop only | key debounce, queue wait and PWM delay, so NFR-1 is **not** shown |

With only this fallback, T-3 and T-5 are partial and the timing part of T-12 and T-15 stays open. The oscilloscope
in the university lab is then the next choice: two channels are enough (PA0 + PA8, PB3 + PA8).

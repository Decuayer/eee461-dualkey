#!/usr/bin/env python3
# DualKey - check_step_c_keys.py
# Origin: own.
# Purpose: C3/C5-C7 counts from a run of sim/scenarios/step-c-keys.yaml: KEY lines in the
#          serial log and key beeps (2 kHz, 100 ms) on the buzzer channel of the VCD.
# Requirements: FR-2, FR-7 (key beep), T-2 (partial).
# Usage: python3 sim/tools/check_step_c_keys.py <keys.vcd> <keys.log>
import re
import sys

sys.path.insert(0, __file__.rsplit('/', 1)[0])
from check_step_b_vcd import load  # noqa: E402


def main():
    ev = load(sys.argv[1])
    log = open(sys.argv[2]).read()
    keys = len(re.findall(r'^KEY\r?$', log, re.M))
    bz = [t for t, _ in ev['D1'] if t > 0]          # t = 0: initial value, not an edge
    bursts, cur = [], [bz[0]]
    for a, b in zip(bz, bz[1:]):
        if b - a > 5e6:
            bursts.append(cur)
            cur = [b]
        else:
            cur.append(b)
    bursts.append(cur)
    lens = [(b[-1] - b[0]) / 1e6 for b in bursts]
    periods = [(y - x) / 1e3 for b in bursts for x, y in zip(b[::2], b[2::2])]
    f = 1e3 / (sum(periods) / len(periods))
    ok = keys == 37 and len(bursts) == 37 and all(abs(x - 100) <= 5 for x in lens) \
        and abs(f - 2.0) <= 0.04
    print(f'KEY lines {keys} (expect 37 = 16 + 20 + 1), beeps {len(bursts)}, '
          f'burst {min(lens):.1f}..{max(lens):.1f} ms, tone {f:.3f} kHz -> '
          f'{"ok" if ok else "OUT OF LIMIT"}')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())

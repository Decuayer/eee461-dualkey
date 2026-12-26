#!/usr/bin/env python3
# DualKey - check_step_b_vcd.py
# Origin: own.
# Purpose: measure the Step B checklist quantities (B5-B9, B11) from a Wokwi logic-analyzer
#          VCD of sim/scenarios/step-b-timing.yaml and print them with the checklist limits.
# Requirements: T-3, T-8 (partial), T-12 path, T-20, FR-4, FR-7, FR-11, NFR-7.
#
# Channels (sim/diagram.json): D0 PA8 servo, D1 PA2 buzzer, D2 PB3 test pin (T3 build),
# D3 PA0 exit button, D4 PA1 door. Simulated time: these are sim results, not bench results.
# Usage: python3 sim/tools/check_step_b_vcd.py <file.vcd> [serial.log]
import re
import sys


def load(path):
    ids, ev, t = {}, {}, 0
    for line in open(path):
        line = line.strip()
        m = re.match(r'\$var \w+ \d+ (\S+) (\S+)', line)
        if m:
            ids[m.group(1)] = m.group(2)
            ev[m.group(2)] = []
            continue
        if line.startswith('#'):
            t = int(line[1:])
            continue
        if line and line[0] in '01' and line[1:] in ids:
            ev[ids[line[1:]]].append((t, int(line[0])))
    return ev   # name -> [(t_ns, level)]


def pulses(edges):
    """High pulses as (t_rise, width) in ns."""
    out, rise = [], None
    for t, v in edges:
        if v == 1:
            rise = t
        elif rise is not None:
            out.append((rise, t - rise))
            rise = None
    return out


def verdict(ok):
    return 'ok' if ok else 'OUT OF LIMIT'


def main():
    ev = load(sys.argv[1])
    log = open(sys.argv[2]).read() if len(sys.argv) > 2 else ''
    res = []

    # B5 / C8: PB3 toggles every tick
    tp = [t for t, _ in ev['D2']][1:]
    d = [(b - a) / 1e6 for a, b in zip(tp, tp[1:])]
    if d:
        res.append(('B5 PB3 level time', f'{min(d):.3f}..{max(d):.3f} ms (n={len(d)})',
                    verdict(all(abs(x - 10.0) <= 0.1 for x in d))))

    # B6: servo at boot
    sp = pulses(ev['D0'])
    first = sp[0]
    boot = [p for p in sp if p[0] < 1.0e9]
    w = [p[1] / 1e3 for p in boot]
    per = [(b[0] - a[0]) / 1e6 for a, b in zip(boot, boot[1:])]
    res.append(('B6 first servo pulse', f't={first[0] / 1e6:.2f} ms, width {first[1] / 1e3:.1f} us',
                verdict(first[0] < 1e9 and abs(first[1] / 1e3 - 600) <= 10)))
    res.append(('B6 widths before exit', f'{min(w):.1f}..{max(w):.1f} us, period '
                f'{min(per):.3f}..{max(per):.3f} ms',
                verdict(all(abs(x - 600) <= 10 for x in w) and all(abs(p - 20) <= 0.1 for p in per))))

    # B7: first exit press -> first 1500 us pulse
    falls = [t for t, v in ev['D3'] if v == 0 and t > 0]
    press = falls[0]
    unl = [p for p in sp if p[0] > press and abs(p[1] / 1e3 - 1500) <= 10]
    lat = (unl[0][0] - press) / 1e6
    res.append(('B7 PA0 edge -> first 1500 us pulse', f'{lat:.2f} ms', verdict(lat < 60)))
    uw = [p[1] / 1e3 for p in sp if unl[0][0] <= p[0] < unl[0][0] + 4.5e9]
    res.append(('B7 unlocked widths', f'{min(uw):.1f}..{max(uw):.1f} us',
                verdict(all(abs(x - 1500) <= 10 for x in uw))))

    # B8: relock 5.0 s after the press
    back = [p for p in sp if p[0] > unl[0][0] and abs(p[1] / 1e3 - 600) <= 10]
    rl = (back[0][0] - press) / 1e9
    res.append(('B8 press -> first 600 us pulse', f'{rl:.3f} s', verdict(5.0 <= rl <= 5.05)))

    # B11: grant beep after the first press
    bz = [t for t, _ in ev['D1'] if t > press]
    bursts, cur = [], [bz[0]]
    for a, b in zip(bz, bz[1:]):
        if b - a > 5e6:
            bursts.append(cur)
            cur = [b]
        else:
            cur.append(b)
    bursts.append(cur)
    b1, b2 = bursts[0], bursts[1]
    per = [(y - x) / 1e3 for x, y in zip(b1[::2], b1[2::2])]
    f = 1e3 / (sum(per) / len(per))
    res.append(('B11 grant tone', f'{f:.3f} kHz', verdict(abs(f - 2.0) <= 0.04)))
    l1, l2 = (b1[-1] - b1[0]) / 1e6, (b2[-1] - b2[0]) / 1e6
    gap = (b2[0] - b1[-1]) / 1e6
    res.append(('B11 bursts / gap', f'{l1:.1f} ms, {l2:.1f} ms, gap {gap:.1f} ms',
                verdict(abs(l1 - 100) <= 5 and abs(l2 - 100) <= 5 and abs(gap - 50) <= 5)))

    # B9: presses after the B13 step -> EXIT frames
    if log:
        n_exit = len(re.findall(r',EXIT,-,OK\*', log))
        presses = len([t for t, v in ev['D3'] if v == 0])
        res.append(('B9 EXIT frames for 11 presses', f'{n_exit}', verdict(n_exit == 11)))
        res.append(('B9 PA0 falling edges (bounce)', f'{presses}', 'info'))

    for name, val, v in res:
        print(f'{name:38s} {val:42s} {v}')
    return 0 if all(v in ('ok', 'info') for _, _, v in res) else 1


if __name__ == '__main__':
    sys.exit(main())

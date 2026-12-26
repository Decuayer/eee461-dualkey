#!/usr/bin/env python3
# DualKey - make_keys_diagram.py
# Origin: own.
# Purpose: derive sim/diagram-keys.json from sim/diagram.json for automated scenarios:
#          the membrane keypad is replaced by 16 pushbuttons wired as the same 4x4 matrix
#          (button 1.l -> row pin, 2.l -> column pin), because wokwi-membrane-keypad has no
#          automation control while wokwi-pushbutton has the documented `pressed` control.
# Requirements: FR-2, FR-3 (sim scenarios for keypad and card + PIN).
#
# Electrically identical for the firmware: a key closes row Rn to column Cm. Button ids:
# k_1 .. k_9, k_0, k_A .. k_D, k_star, k_hash. Default contact bounce is kept on purpose
# (exercises the 2-sample debounce). Optional variants for C14:
#   --no-oled / --no-rfid   drop that part and its wires.
# Usage: python3 sim/tools/make_keys_diagram.py [--no-oled] [--no-rfid] [-o out.json]
import json
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent.parent
KEYS = [['1', '2', '3', 'A'], ['4', '5', '6', 'B'], ['7', '8', '9', 'C'], ['*', '0', '#', 'D']]
NAME = {'*': 'star', '#': 'hash'}


def main(argv):
    out = HERE / 'diagram-keys.json'
    if '-o' in argv:
        out = pathlib.Path(argv[argv.index('-o') + 1])
    d = json.loads((HERE / 'diagram.json').read_text())
    drop = set()
    if '--no-oled' in argv:
        drop.add('oled')
    if '--no-rfid' in argv:
        drop.add('rfid')

    kp = next(p for p in d['parts'] if p['id'] == 'keypad')
    x0, y0 = kp['left'], kp['top']
    row_pin = {}
    col_pin = {}
    for c in d['connections']:
        if c[0].startswith('keypad:R'):
            row_pin[int(c[0][-1])] = c[1]
        if c[0].startswith('keypad:C'):
            col_pin[int(c[0][-1])] = c[1]
    assert len(row_pin) == 4 and len(col_pin) == 4

    parts = [p for p in d['parts'] if p['id'] != 'keypad' and p['id'] not in drop]
    conns = [c for c in d['connections']
             if not c[0].startswith('keypad:') and c[0].split(':')[0] not in drop]
    for r, row in enumerate(KEYS):
        for col, k in enumerate(row):
            pid = 'k_' + NAME.get(k, k)
            parts.append({'type': 'wokwi-pushbutton', 'id': pid,
                          'top': y0 + 20 + 70 * r, 'left': x0 + 20 + 65 * col,
                          'attrs': {'color': 'black', 'label': k}})
            conns.append([pid + ':1.l', row_pin[r + 1], 'gray', []])
            conns.append([pid + ':2.l', col_pin[col + 1], 'brown', []])
    d['parts'] = parts
    d['connections'] = conns
    out.write_text(json.dumps(d, indent=2) + '\n')
    print('written', out)


if __name__ == '__main__':
    main(sys.argv[1:])

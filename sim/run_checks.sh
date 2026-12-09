#!/usr/bin/env bash
# DualKey - run_checks.sh
# Origin: own.
# Purpose: run every Wokwi scenario of the Step B/C bring-up and the VCD/log checks;
#          results are SIM results (simulated time and models), never bench results.
# Requirements: T-3, T-8/T-12/T-20 paths, FR-1/2/4/6/7/11/12/13 (sim parts).
# Needs: wokwi-cli + WOKWI_CLI_TOKEN, the sim-demo build (cd firmware &&
#        cmake --preset sim-demo && cmake --build --preset sim-demo).
set -euo pipefail
cd "$(dirname "$0")"
W=${WOKWI_CLI:-wokwi-cli}
mkdir -p out
python3 tools/make_keys_diagram.py >/dev/null
fail=0
run() { echo "== $1"; shift; "$W" . "$@" 2>&1 | grep -E "completed|Timeout|Error" || true; }

run step-b-bsp     --scenario scenarios/step-b-bsp.yaml --timeout 15000
run step-b-timing  --scenario scenarios/step-b-timing.yaml --timeout 30000 \
                   --serial-log-file out/timing.log --vcd-file out/timing.vcd
python3 tools/check_step_b_vcd.py out/timing.vcd out/timing.log || fail=1
run step-c-card    --scenario scenarios/step-c-card.yaml --timeout 30000 \
                   --serial-log-file out/card.log
n=$(grep -c '^CARD' out/card.log || true)
echo "C12 CARD lines: $n (expect 3)"; [ "$n" = 3 ] || fail=1
run step-c-keys    --diagram-file diagram-keys.json --scenario scenarios/step-c-keys.yaml \
                   --timeout 30000 --serial-log-file out/keys.log --vcd-file out/keys.vcd
python3 tools/check_step_c_keys.py out/keys.vcd out/keys.log || fail=1
for v in no-oled no-rfid; do
  python3 tools/make_keys_diagram.py --$v -o out/diagram-$v.json >/dev/null
  "$W" . --diagram-file out/diagram-$v.json --timeout 3000 --serial-log-file out/$v.log \
    >/dev/null 2>&1 || true
  echo "C14 $v: $(tr -d '\r' < out/$v.log | grep -E 'not found' || echo MISSING)," \
       "banners $(grep -c 'DualKey fw' out/$v.log)"
done
exit $fail

#!/usr/bin/env bash
# DualKey - run_checks.sh
# Origin: own.
# Purpose: run every Wokwi scenario of Steps B/C (demo build) and D (application build);
#          results are SIM results (simulated time and models), never bench results.
# Requirements: T-3, T-8/T-12/T-20 paths, FR-1/2/4/6/7/11/12/13 (sim parts).
# Needs: wokwi-cli + WOKWI_CLI_TOKEN, the sim-demo build (cd firmware &&
#        cmake --preset sim-demo && cmake --build --preset sim-demo; same for sim).
# Usage: sim/run_checks.sh [bc|d|all]   (all takes ~15 min of the Wokwi CI quota)
set -euo pipefail
cd "$(dirname "$0")"
W=${WOKWI_CLI:-wokwi-cli}
what=${1:-all}
mkdir -p out
python3 tools/make_keys_diagram.py >/dev/null
fail=0
run() { echo "== $1"; shift; "$W" . "$@" 2>&1 | grep -E "completed|Timeout|Error" || true; }

if [ "$what" != d ]; then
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
fi

if [ "$what" != bc ]; then
python3 tools/gen_step_d.py --check || fail=1
cd ..                                   # root wokwi.toml = application build
for n in access lockout uart; do
  echo "== step-d-$n"
  "$W" . --diagram-file sim/diagram-keys.json --scenario "sim/scenarios/step-d-$n.yaml" \
    --timeout 100000 --serial-log-file "sim/out/d-$n.log" > "sim/out/d-$n.txt" 2>&1 || true
  grep -E "completed|Timeout|rror" "sim/out/d-$n.txt" || true
  grep -q "completed successfully" "sim/out/d-$n.txt" || fail=1
done
# T-6: between the first LOCKOUT START and END no GRANT/ADMIN/DENY may appear
if awk '/LOCKOUT,U00,START/{l=1;next} /LOCKOUT,U00,END/{l=0} l&&/GRANT|ADMIN|DENY/{bad=1} END{exit !bad}' \
     sim/out/d-lockout.log; then echo "lockout: frame during lockout"; fail=1; fi
fi
exit $fail

#!/usr/bin/env bash
# DualKey - run_all_sim.sh
# Origin: own.
# Purpose: build both simulator images and run every Wokwi scenario of Steps A, B, C and D
#          in one go, with all log/VCD checks and one summary table. Results are SIM
#          results (Wokwi models, simulated time), never bench results.
# Requirements: sim part of T-1..T-8, T-10, T-12..T-14, T-20, T-21.
#
# Usage:
#   scripts/run_all_sim.sh             everything (about 15-20 min of Wokwi CI quota)
#   scripts/run_all_sim.sh --resume    skip scenarios that already passed with the same
#                                      firmware, diagram and scenario (after a quota stop)
#   scripts/run_all_sim.sh --only d    only scenarios whose name starts with "d"
#   scripts/run_all_sim.sh --vscode    no CI quota: prepare sim/out/vscode/ for the Wokwi VS
#                                      Code extension. It cannot run scenario files, so this
#                                      writes a step list to click through by hand.
#   scripts/run_all_sim.sh --check NAME LOG   check a serial log saved from such a run
#   --no-build                         use the images that are already built
# Needs: arm-none-eabi-gcc, cmake, ninja, python3; CLI mode also wokwi-cli (or WOKWI_CLI=path)
#        and WOKWI_CLI_TOKEN. Exit: 0 all pass, 1 a check failed, 2 incomplete (quota/setup).
set -euo pipefail
cd "$(dirname "$0")/.."

OUT=sim/out
WALL_S=${WALL_S:-330}                  # the free plan cuts a run after 5 min of real time
mode=cli build=1 resume=0 only=""
while [ $# -gt 0 ]; do
  case $1 in
    --vscode) mode=vscode ;;
    --resume) resume=1 ;;
    --no-build) build=0 ;;
    --only) only=${2:?--only needs a name prefix}; shift ;;
    --check) exec python3 sim/tools/manual_steps.py --check "${2:?scenario name}" "${3:?log file}" ;;
    -h|--help) sed -n '2,21p' "$0"; exit 0 ;;
    *) echo "unknown option: $1 (see --help)"; exit 2 ;;
  esac
  shift
done

# name | image | diagram | scenario (- = none, run until the timeout) | timeout ms | VCD
SCENARIOS='
a-boot|demo|diagram.json|step-a-boot|5000|-
b-bsp|demo|diagram.json|step-b-bsp|15000|-
b-timing|demo|diagram.json|step-b-timing|30000|vcd
c-card|demo|diagram.json|step-c-card|30000|-
c-keys|demo|diagram-keys.json|step-c-keys|30000|vcd
c-no-oled|demo|out/diagram-no-oled.json|-|3000|-
c-no-rfid|demo|out/diagram-no-rfid.json|-|3000|-
d-access|app|diagram-keys.json|step-d-access|90000|-
d-lockout|app|diagram-keys.json|step-d-lockout|90000|-
d-uart|app|diagram-keys.json|step-d-uart|90000|-
'

mkdir -p "$OUT"
python3 sim/tools/make_keys_diagram.py >/dev/null
for v in no-oled no-rfid; do
  python3 sim/tools/make_keys_diagram.py --$v -o "$OUT/diagram-$v.json" >/dev/null
done
python3 sim/tools/gen_step_d.py --check || { echo "run: python3 sim/tools/gen_step_d.py"; exit 2; }

if [ $build = 1 ]; then
  command -v arm-none-eabi-gcc >/dev/null || { echo "arm-none-eabi-gcc is not on PATH"; exit 2; }
  for p in sim-demo sim; do
    echo "== build $p"
    (cd firmware && cmake --preset $p >/dev/null && cmake --build --preset $p) >"$OUT/build-$p.txt" 2>&1 \
      || { tail -20 "$OUT/build-$p.txt"; exit 2; }
  done
fi
for p in sim-demo sim; do
  [ -f firmware/build/$p/dualkey.bin ] || { echo "missing firmware/build/$p/dualkey.bin"; exit 2; }
done

if [ $mode = vscode ]; then
  python3 sim/tools/manual_steps.py --prepare "$OUT/vscode"
  exit 0
fi

W=${WOKWI_CLI:-$(command -v wokwi-cli || echo "$HOME/.local/bin/wokwi-cli")}
command -v "$W" >/dev/null || { echo "wokwi-cli not found (set WOKWI_CLI=path)"; exit 2; }
[ -n "${WOKWI_CLI_TOKEN:-}" ] || { echo "WOKWI_CLI_TOKEN is not set"; exit 2; }

# Extra checks on the log/VCD of one run; prints one line of evidence, returns non-zero on a miss.
post_check() {
  local log="$OUT/$1.log" n part
  case $1 in
    b-timing) if ! python3 sim/tools/check_step_b_vcd.py "$OUT/$1.vcd" "$log" >"$OUT/$1.check.txt" 2>&1
              then echo "VCD check failed, see $OUT/$1.check.txt"; return 1; fi
              echo "VCD limits ok, see $OUT/$1.check.txt" ;;
    c-keys)   python3 sim/tools/check_step_c_keys.py "$OUT/$1.vcd" "$log" 2>&1 | tail -1 ;;
    c-card)   n=$(grep -c '^CARD' "$log" || true); echo "$n CARD lines (expect 3)"; [ "$n" = 3 ] ;;
    c-no-*)   part=RC522; [ "$1" != c-no-oled ] || part=OLED
              n=$(grep -c 'DualKey fw' "$log" || true)
              echo "'$part not found' expected, $n banner(s)"
              grep -q "$part not found" "$log" && [ "$n" = 1 ] ;;
    d-lockout) # T-6: no GRANT/ADMIN/DENY between LOCKOUT START and END
              if awk '/LOCKOUT,U00,START/{l=1;next} /LOCKOUT,U00,END/{l=0}
                      l&&/GRANT|ADMIN|DENY/{bad=1} END{exit !bad}' "$log"
              then echo "a frame was sent during the lockout"; return 1; fi
              echo "no access frame during the lockout" ;;
    d-*)      echo "frames: $(grep -c '^\$EVT' "$log" || true)" ;;
    *)        echo "-" ;;
  esac
}

rows="" fail=0 incomplete=0 stop=""
add() { rows="$rows| $1 | $2 | $3 |
"; printf '%-10s %-8s %s\n' "$1" "$2" "$3"; }

while IFS='|' read -r name image diagram scn timeout vcd <&3; do
  [ -n "$name" ] || continue
  case $name in "$only"*) ;; *) continue ;; esac
  if [ -n "$stop" ]; then add "$name" "not run" "$stop"; incomplete=1; continue; fi

  dir=sim; bin=firmware/build/sim-demo/dualkey.bin
  if [ "$image" = app ]; then dir=.; bin=firmware/build/sim/dualkey.bin; fi
  scnfile=""; [ "$scn" = - ] || scnfile=sim/scenarios/$scn.yaml
  key=$(cat "$bin" "sim/$diagram" ${scnfile:+"$scnfile"} | shasum | cut -c1-40)
  if [ $resume = 1 ] && [ "$(cat "$OUT/$name.pass" 2>/dev/null || true)" = "$key" ]; then
    add "$name" "sim pass" "unchanged since the last pass"; continue
  fi

  set -- "$dir" --diagram-file "$PWD/sim/$diagram" --timeout "$timeout" \
         --serial-log-file "$PWD/$OUT/$name.log"
  [ -z "$scnfile" ] || set -- "$@" --scenario "$PWD/$scnfile"
  [ "$vcd" = - ] || set -- "$@" --vcd-file "$PWD/$OUT/$name.vcd"
  for try in 1 2 3; do
    # never judge the files of an old run
    rm -f "${OUT:?}/${name:?}.log" "${OUT:?}/${name:?}.vcd" "${OUT:?}/${name:?}.pass"
    perl -e 'alarm shift; exec @ARGV' "$WALL_S" "$W" "$@" >"$OUT/$name.txt" 2>&1 </dev/null || true
    if grep -qi 'quota' "$OUT/$name.txt"; then stop="Wokwi CI quota used up"; break; fi
    # only connection problems are retried; repeating a run cut after 5 min would burn quota
    grep -qiE 'WebSocket|ECONN|ENOTFOUND|fetch failed|socket hang up' "$OUT/$name.txt" || break
    echo "   $name: connection problem, try $try"
  done
  if [ -n "$stop" ]; then add "$name" "not run" "$stop"; incomplete=1; continue; fi

  touch "$OUT/$name.log"
  ran=1
  if [ -n "$scnfile" ]; then
    grep -q 'completed successfully' "$OUT/$name.txt" || ran=0
  else
    grep -q 'DualKey fw' "$OUT/$name.log" || ran=0            # these end with the timeout
  fi
  if [ $ran = 0 ]; then
    add "$name" "FAIL" "$(tail -1 "$OUT/$name.txt" | tr '|' '/' | cut -c1-110)"; fail=1
  elif note=$(post_check "$name"); then
    echo "$key" >"$OUT/$name.pass"; add "$name" "sim pass" "$note"
  else
    add "$name" "FAIL" "$note"; fail=1
  fi
done 3<<EOT
$SCENARIOS
EOT

[ -n "$rows" ] || { echo "no scenario name starts with '$only'"; exit 2; }
{
  echo "# Wokwi run $(date '+%d.%m.%Y %H:%M')"
  echo
  echo "Commit $(git rev-parse --short HEAD)$(git diff --quiet HEAD || echo ' + local changes'). Sim results only, not bench results."
  echo
  echo "| Scenario | Result | Note |"
  echo "|---|---|---|"
  printf '%s' "$rows"
} >"$OUT/summary.md"
echo "summary: $OUT/summary.md"
[ $fail = 0 ] || exit 1
if [ $incomplete = 1 ]; then echo "incomplete: run again with --resume"; exit 2; fi

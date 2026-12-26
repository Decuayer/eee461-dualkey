#!/usr/bin/env bash
# DualKey - project rule checks (run locally and in CI).
# Origin: own.
# 1. Forbidden HAL calls (proposal 5.2): TIM/ADC/FLASH/IWDG/CRC/DMA/EXTI/PWR must be
#    register-level. HAL_GPIO_* is allowed only in Core/Src/stm32f1xx_hal_msp.c.
# 2. Every own source file has an "Origin:" header line.
# 3. No dynamic allocation, no printf-family in firmware code.
set -euo pipefail
cd "$(dirname "$0")/.."

fail=0
own_dirs=(firmware/Core firmware/bsp firmware/devices firmware/app firmware/ports)
existing=()
for d in "${own_dirs[@]}"; do [[ -d $d ]] && existing+=("$d"); done

# CubeMX-template files we keep verbatim (third-party headers inside them).
vendored='firmware/Core/Src/system_stm32f1xx.c|firmware/Core/Inc/stm32f1xx_hal_conf.h'

hits=$(grep -rnE '\bHAL_(TIM|ADC|FLASH|FLASHEx|IWDG|CRC|DMA|EXTI|PWR)_[A-Za-z_]+\s*\(' "${existing[@]}" \
        --include='*.c' --include='*.h' | grep -vE "$vendored" || true)
if [[ -n $hits ]]; then
  echo "ERROR: forbidden HAL call (must be register-level, proposal 5.2):"; echo "$hits"; fail=1
fi

hits=$(grep -rnE '\bHAL_GPIO_[A-Za-z_]+\s*\(' "${existing[@]}" --include='*.c' \
        | grep -v 'firmware/Core/Src/stm32f1xx_hal_msp.c' || true)
if [[ -n $hits ]]; then
  echo "ERROR: HAL_GPIO_* outside the MSP init boilerplate:"; echo "$hits"; fail=1
fi

hits=$(grep -rnE '\b(malloc|calloc|realloc|free|printf|sprintf|snprintf)\s*\(' "${existing[@]}" \
        --include='*.c' --include='*.h' | grep -vE "$vendored" || true)
if [[ -n $hits ]]; then
  echo "ERROR: dynamic allocation or printf-family in firmware:"; echo "$hits"; fail=1
fi

while IFS= read -r f; do
  if ! head -n 12 "$f" | grep -q 'Origin:'; then
    if [[ ! $f =~ ^($vendored)$ ]] && ! head -n 30 "$f" | grep -q 'STMicroelectronics'; then
      echo "ERROR: missing 'Origin:' header: $f"; fail=1
    fi
  fi
done < <(find "${existing[@]}" tests/host -type f \( -name '*.c' -o -name '*.h' \) | sort)

# 4) generated font table must match its glyph art
if ! python3 tools/font/gen_font5x7.py --check; then fail=1; fi

if [[ $fail -eq 0 ]]; then echo "check_rules: OK"; fi
exit $fail

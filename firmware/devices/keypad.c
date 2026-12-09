/*
 * DualKey - keypad.c
 * Origin: own (register-level: GPIOB BSRR/IDR through bsp/gpio; no HAL_GPIO_*).
 * Purpose: 4x4 keypad matrix scan in the TIM3 tick, debounce in app/key_debounce.
 * Requirements: FR-2, T-2, T-3 (scan runs in the same ISR as the PB3 toggle),
 *               T-7 / T-15 probes (PB3 set when a key / '#' is accepted).
 *
 * Wiring (proposal 6.2.1): rows R1..R4 = PB12..PB15, open-drain, idle released
 * (ODR = 1 -> Hi-Z); cols C1..C4 = PB8..PB11, input with internal pull-up
 * (CNF = 10, ODR = 1; RM0008 9.1.1, R_PU 30..50 k).
 * One full scan: for each row pull it low (BSRR reset half), wait KP_SETTLE_US for the
 * column lines, read IDR[11:8] (pressed key -> 0), release the row (BSRR set half).
 * Released columns recharge through the 40 k pull-up; with ~50 pF of keypad and pin
 * capacitance tau is ~2 us, so 5 us settle gives > 2 tau. 4 rows -> ~22 us per tick
 * (proposal 7.3: "TIM3 keypad scan about 20 us").
 * Open-drain rows mean two pressed keys in one column can never short a driven-high
 * row to a driven-low one.
 */
#include "keypad.h"

#include "gpio.h"
#include "key_debounce.h"
#include "stm32f1xx.h"
#include "testpin.h"
#include "ts_tim4.h"

#define KP_ROW0_PIN   12u
#define KP_COL0_PIN   8u
#define KP_ROWS       4u
#define KP_COLS       4u
#define KP_COL_MASK   0xFu
#define KP_SETTLE_US  5u

static event_queue_t *s_q;
static key_debounce_t s_kd;   /* touched only in the TIM3 ISR after init */

void keypad_init(event_queue_t *q)
{
    s_q = q;
    kd_init(&s_kd);
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;
    (void)RCC->APB2ENR;
    for (uint32_t r = 0u; r < KP_ROWS; r++) {
        gpio_set(GPIOB, KP_ROW0_PIN + r);                   /* released before mode set */
        gpio_pin_cfg(GPIOB, KP_ROW0_PIN + r, GPIO_CFG_OUT_OD_2MHZ);
    }
    for (uint32_t c = 0u; c < KP_COLS; c++) {
        gpio_set(GPIOB, KP_COL0_PIN + c);                   /* ODR = 1 selects pull-up */
        gpio_pin_cfg(GPIOB, KP_COL0_PIN + c, GPIO_CFG_IN_PULL);
    }
}

/* Raw code of the pad: KD_RAW_NONE, 1..16 (row * 4 + col + 1) or KD_RAW_MULTI. */
static uint8_t scan_raw(void)
{
    uint8_t found = KD_RAW_NONE;
    bool multi = false;
    for (uint32_t r = 0u; r < KP_ROWS; r++) {
        gpio_clr(GPIOB, KP_ROW0_PIN + r);
        ts_delay_us(KP_SETTLE_US);
        const uint32_t cols = (~(GPIOB->IDR >> KP_COL0_PIN)) & KP_COL_MASK;   /* 1 = pressed */
        gpio_set(GPIOB, KP_ROW0_PIN + r);
        if (cols == 0u) {
            continue;
        }
        if ((found != KD_RAW_NONE) || ((cols & (cols - 1u)) != 0u)) {
            multi = true;                                   /* keep scanning: rows released */
            continue;
        }
        uint32_t c = 0u;
        while ((cols & (1uL << c)) == 0u) {
            c++;
        }
        found = (uint8_t)((r * KP_COLS) + c + 1u);
    }
    return multi ? (uint8_t)KD_RAW_MULTI : found;
}

void keypad_scan_10ms(void)
{
    const uint8_t code = kd_step(&s_kd, scan_raw());
    if (code == 0u) {
        return;
    }
    const char key = kd_code_to_char(code);
    TP_T7_SET();                                   /* T-7: key accepted -> '*' on OLED */
    if (key == '#') {
        TP_T15_SET();                              /* T-15: last PIN key -> unlock pulse */
    }
    const event_t ev = { EV_KEY, (uint8_t)key, 0u, ts_now_ms() };
    (void)eq_push(s_q, &ev);                       /* a full queue is counted */
}

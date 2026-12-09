/*
 * DualKey - config.h
 * Origin: own.
 * Purpose: single place for every numeric requirement and clock/timer constant,
 *          with compile-time checks that the timer settings give the required rates.
 * Requirements: FR-2..FR-5, FR-7, FR-12, FR-13, NFR-1, NFR-2, NFR-6, NFR-9
 *               (values copied from the proposal, sections 4 and 6.2.1).
 */
#ifndef DUALKEY_CONFIG_H
#define DUALKEY_CONFIG_H

#ifndef DUALKEY_FW_VERSION
#define DUALKEY_FW_VERSION "0.0.0"
#endif

/* ---- Clock tree (proposal 5.1, RM0008 7.2) ------------------------------ */
#define CFG_HSE_HZ          8000000u
#define CFG_SYSCLK_HZ       72000000u   /* HSE x 9 */
#define CFG_PCLK1_HZ        36000000u   /* APB1 /2 */
#define CFG_PCLK2_HZ        72000000u   /* APB2 /1 */
/* RM0008 7.2 (Fig. 8 clock tree): if the APBx prescaler is not 1, the timer
 * kernel clock is 2 x PCLKx. APB1 = /2 so TIM2/3/4 run at 72 MHz, not 36 MHz. */
#define CFG_TIM_APB1_HZ     (2u * CFG_PCLK1_HZ)
#define CFG_TIM_APB2_HZ     CFG_PCLK2_HZ /* TIM1, APB2 prescaler = 1 */

/* ---- TIM3 system tick: 100 Hz (FR-2 scan period 10 ms) ------------------ */
#define CFG_TIM3_PSC        7199u
#define CFG_TIM3_ARR        99u
#define CFG_TICK_HZ         100u
#define CFG_TICK_MS         10u

/* ---- TIM4 free-running 1 MHz timestamp -------------------------------- */
#define CFG_TIM4_PSC        71u

/* ---- TIM1 servo PWM 50 Hz (FR-4) -------------------------------------- */
#define CFG_TIM1_PSC        71u
#define CFG_TIM1_ARR        19999u
#define CFG_SERVO_LOCKED_US   600u
#define CFG_SERVO_UNLOCKED_US 1500u

/* ---- TIM2 buzzer, 1 MHz kernel (FR-7, FR-12) -------------------------- */
#define CFG_TIM2_PSC        71u
#define CFG_BUZ_ARR_2KHZ    499u
#define CFG_BUZ_ARR_1KHZ    999u
#define CFG_BUZ_ARR_4KHZ    249u

/* ---- Behaviour (section 4 / Fig. 3) ----------------------------------- */
#define CFG_PIN_DIGITS          4u
#define CFG_PIN_TIMEOUT_MS      10000u
#define CFG_RELOCK_MS           5000u
#define CFG_LOCKOUT_FAILS       3u
#define CFG_LOCKOUT_MS          30000u
#define CFG_DENIED_MS           2000u
#define CFG_DOOR_ALARM_MS       15000u
#define CFG_ADMIN_TIMEOUT_MS    30000u
#define CFG_SAME_UID_IGNORE_MS  2000u
#define CFG_KEY_BEEP_MS         100u
#define CFG_DENY_TONE_MS        1000u
#define CFG_EXIT_LOCKOUT_MS     30u
#define CFG_RFID_POLL_MS        100u
#define CFG_ADC_PERIOD_MS       1000u
#define CFG_OLED_IDLE_OFF_MS    30000u
#define CFG_MAX_USERS           20u

/* ---- Supply monitor (FR-13) ------------------------------------------- */
#define CFG_VLOW_WARN_MV        4500u
#define CFG_VLOW_HYST_MV        100u

/* ---- UART link (FR-10) ------------------------------------------------ */
#define CFG_UART_BAUD           115200u
#define CFG_TX_QUEUE_FRAMES     16u

/* ---- Event queue (proposal 7.1) --------------------------------------- */
#define CFG_EVENT_QUEUE_LEN     32u

/* ---- Compile-time checks: the configured timers give the required rates -- */
_Static_assert(CFG_SYSCLK_HZ == CFG_HSE_HZ * 9u, "PLL must be HSE x 9");
_Static_assert(CFG_TIM_APB1_HZ == 72000000u, "APB1 timer clock must be 72 MHz (x2 rule)");
_Static_assert(CFG_TIM_APB1_HZ / (CFG_TIM3_PSC + 1u) / (CFG_TIM3_ARR + 1u) == CFG_TICK_HZ,
               "TIM3 must give a 100 Hz tick");
_Static_assert(CFG_TIM_APB1_HZ / (CFG_TIM4_PSC + 1u) == 1000000u, "TIM4 must count at 1 MHz");
_Static_assert(CFG_TIM_APB1_HZ / (CFG_TIM2_PSC + 1u) == 1000000u, "TIM2 must count at 1 MHz");
_Static_assert(CFG_TIM_APB2_HZ / (CFG_TIM1_PSC + 1u) / (CFG_TIM1_ARR + 1u) == 50u,
               "TIM1 must give a 50 Hz servo frame");
_Static_assert(1000000u / (CFG_BUZ_ARR_2KHZ + 1u) == 2000u, "2 kHz key beep");
_Static_assert(1000000u / (CFG_BUZ_ARR_1KHZ + 1u) == 1000u, "1 kHz deny tone");
_Static_assert(1000000u / (CFG_BUZ_ARR_4KHZ + 1u) == 4000u, "4 kHz alarm");
_Static_assert((CFG_EVENT_QUEUE_LEN & (CFG_EVENT_QUEUE_LEN - 1u)) == 0u, "queue length: power of 2");
_Static_assert((CFG_TX_QUEUE_FRAMES & (CFG_TX_QUEUE_FRAMES - 1u)) == 0u, "TX queue: power of 2");

#endif /* DUALKEY_CONFIG_H */

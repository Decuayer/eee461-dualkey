/*
 * DualKey - main.c
 * Origin: own (SystemClock_Config follows the STM32CubeMX pattern; HAL is used
 *         only for the RCC clock tree here, proposal 5.2).
 * Purpose: start-up order and the foreground/background super-loop (proposal 7.1).
 * Requirements: NFR-7 (bolt LOCKED within 1 s after any reset), FR-10 (BOOT frame).
 *
 * main.c owns the drivers and the loop; what the system does with the events is in
 * runner.h: app_run.c (application) or demo_bsp.c (bring-up presets).
 */
#include "main.h"

#include <string.h>

#include "adc1.h"
#include "afio.h"
#include "buzzer.h"
#include "card_dedup.h"
#include "clock.h"
#include "config.h"
#include "event_queue.h"
#include "exti.h"
#include "gpio.h"
#include "i2c1.h"
#include "iso14443a.h"
#include "iwdg.h"
#include "keypad.h"
#include "leds.h"
#include "mfrc522.h"
#include "port_reset.h"
#include "port_time.h"
#include "port_uart.h"
#include "protocol.h"
#include "protocol_codes.h"
#include "pwm_tim2.h"
#include "runner.h"
#include "servo.h"
#include "spi1.h"
#include "ssd1306.h"
#include "stack_mark.h"
#include "supply_mon.h"
#include "testpin.h"
#include "tick_tim3.h"
#include "ts_tim4.h"
#include "usart1.h"
#include "usart1_io.h"

#ifdef SIM_BUILD
#define BUILD_KIND "sim"
#else
#define BUILD_KIND "hw"
#endif

#define OLED_FAILS_MAX   3u       /* proposal 7.5: bus reset + re-init after 3 NACKs */
#define OLED_RETRY_MS    5000u    /* look again for a missing display                */
#define RFID_TRIES       3u       /* proposal 7.5: 3 tries on a CRC/BCC/frame error  */

static void SystemClock_Config(void);
static void on_tick_10ms(void);
static void rfid_poll(void);
static void oled_service(void);
static void adc_service(void);

static volatile uint8_t s_beat_div;
static event_queue_t s_events;

static bool s_adc_ok;
static uint32_t s_next_adc_ms;

/* OLED: 1 KB frame buffer, flushed from the main loop only (never from an ISR). */
static oled_fb_t s_fb;
static bool s_oled_ok;
static bool s_oled_lit;
static uint8_t s_oled_fails;
static uint32_t s_oled_retry_ms;

/* RFID: polled from the main loop every 100 ms (FR-1). */
static bool s_rfid_ok;
static card_dedup_t s_dedup;

int main(void)
{
    stack_paint();            /* T-22 watermark, before the stack grows */
    /* Read reset flags before anything else can disturb them. */
    const port_reset_cause_t reset_cause = port_reset_cause_read_and_clear();

    HAL_Init();               /* SysTick 1 kHz (prio 0), NVIC priority group 4 */
    SystemClock_Config();     /* HSE 8 MHz x 9 = 72 MHz, APB1 36 MHz, APB2 72 MHz */
    if (!clock_verify()) {
        Error_Handler();      /* timer prescalers in config.h would be wrong */
    }

    servo_init_locked();      /* NFR-7: first peripheral action after the clock:
                               * CCR1 = 600 us, PA8 connected at a period start
                               * (<= 20 ms), long before OLED/RFID init. */
    iwdg_init();              /* 1.0 s; from here on a hang (even in init) resets */
    ts_tim4_init();           /* time base for t_ms, lock-outs, latency stamps */
    afio_init();              /* SWJ_CFG = 010 before PB3/PB4 are touched */
    s_adc_ok = adc1_init();   /* ADCPRE /6, calibration (bounded wait) */
    gpio_heartbeat_init();    /* also enables the GPIOA/B/C + AFIO clocks */
    testpin_init();
    leds_init();
    led_red(true);            /* locked */
    pwm_tim2_init();
    buzzer_init();
    eq_init(&s_events);
    exti_init(&s_events);
    keypad_init(&s_events);
    tick_tim3_init(on_tick_10ms);
    usart1_init();
    usart1_io_init(&s_events);   /* DMA1 Ch4 TX queue, RXNE line input */

    static const char banner[] = "DualKey fw " DUALKEY_FW_VERSION " (" BUILD_KIND ")\r\n";
    port_uart_write(banner, sizeof banner - 1u);

    log_evt(EVT_BOOT, EVT_ID_NONE, proto_reset_cause_str(reset_cause));

    s_oled_ok = i2c1_init() && ssd1306_init(&s_fb);   /* ~25 ms, bounded by timeouts */
    s_oled_lit = s_oled_ok;
    uint8_t rc_ver = 0u;
    s_rfid_ok = spi1_init() && mfrc522_init(&rc_ver);   /* ~55 ms (reset wait) */
    runner_init(&s_fb, s_oled_ok, s_rfid_ok, rc_ver);

    s_next_adc_ms = port_time_ms();
    uint32_t next_rfid_ms = port_time_ms();
    for (;;) {                                /* stages of proposal 7.1 */
        event_t ev;
        while (eq_pop(&s_events, &ev)) {      /* (1) events first: exit, keys, door, UART */
            runner_event(&ev);
        }
        if (s_rfid_ok && ((int32_t)(port_time_ms() - next_rfid_ms) >= 0)) {   /* (2) */
            next_rfid_ms = port_time_ms() + CFG_RFID_POLL_MS;
            rfid_poll();
        }
        runner_poll();                        /* (3) timeouts, outputs, drawing */
        oled_service();                       /*     changed pages only, <= 24 ms */
        /* (4) log frames leave by DMA1 Ch4 on their own (port_uart_write) */
        adc_service();                        /* (5) */
        iwdg_refresh();                       /* (6) */
        if (eq_count(&s_events) == 0u) {
            __WFI();                          /* (7) sleep; the 10 ms tick bounds it */
        }
    }
}

void log_evt(const char *code, const char *id, const char *result)
{
    char frame[PROTO_MAX_LINE];
    const size_t n = proto_build_evt(frame, sizeof frame, port_time_ms(), code, id, result);
    if (n > 0u) {
        (void)port_uart_write(frame, n);
    }
}

void log_text(const char *line)
{
    char t[PROTO_MAX_LINE];
    size_t n = strlen(line);
    if (n > (sizeof t - 2u)) {
        n = sizeof t - 2u;
    }
    memcpy(t, line, n);
    t[n++] = '\r';
    t[n++] = '\n';
    (void)port_uart_write(t, n);
}

static void rfid_poll(void)
{
    picc_uid_t uid;
    picc_status_t st = PICC_NO_CARD;
    const uint32_t t0 = ts_now_us();
    for (uint8_t i = 0u; i < RFID_TRIES; i++) {
        st = picc_read_uid(&uid);
        if ((st == PICC_OK) || (st == PICC_NO_CARD)) {
            break;                             /* only real read errors are retried */
        }
    }
    if (st != PICC_OK) {
        return;
    }
    const uint32_t dt = ts_now_us() - t0;
    picc_halt();                               /* resting card is not read again */
    if (card_dedup_accept(&s_dedup, &uid, port_time_ms(), CFG_SAME_UID_IGNORE_MS)) {
        runner_card(&uid, dt);
    }
}

/* Flush changed pages; after 3 failures in a row reset the bus and re-init the display.
 * A missing display is looked for every 5 s, so it can be plugged in later. */
static void oled_service(void)
{
    if (!s_oled_ok) {
        if ((int32_t)(port_time_ms() - s_oled_retry_ms) < 0) {
            return;
        }
        s_oled_retry_ms = port_time_ms() + OLED_RETRY_MS;
        if (!i2c1_init() || !ssd1306_init(&s_fb)) {
            return;
        }
        s_oled_ok = true;
        s_oled_lit = true;
        s_oled_fails = 0u;
        runner_redraw();
    }
    bool ok = true;
    if (s_fb.dirty != 0u) {
        ok = ssd1306_flush(&s_fb);
    }
    const bool lit = runner_display_on();
    if (ok && (lit != s_oled_lit)) {           /* blank after 30 s idle */
        ok = ssd1306_power(lit);
        if (ok) {
            s_oled_lit = lit;
        }
    }
    if (ok) {
        s_oled_fails = 0u;
        return;
    }
    s_oled_fails++;
    if (s_oled_fails >= OLED_FAILS_MAX) {
        s_oled_ok = false;
        s_oled_retry_ms = port_time_ms();      /* first re-init in the next pass */
    }
}

static void adc_service(void)
{
    if ((int32_t)(port_time_ms() - s_next_adc_ms) < 0) {
        return;
    }
    s_next_adc_ms += CFG_ADC_PERIOD_MS;
    g_stack_used = stack_used_bytes();         /* T-22 */
    uint16_t raw = 0u;
    if (s_adc_ok && adc1_read_avg(8u, &raw)) {
        runner_supply(supply_raw_to_mv(raw));
    }
}

/* TIM3 ISR context, every 10 ms (NVIC prio 2). Keep short. */
static void on_tick_10ms(void)
{
    keypad_scan_10ms();                      /* ~22 us, FR-2 */
    exti_tick_10ms();                        /* exit button release check */
    buzzer_tick_10ms();
    s_beat_div++;
    if (s_beat_div >= 50u) {                 /* 500 ms -> 1 Hz heartbeat */
        s_beat_div = 0u;
        gpio_heartbeat_toggle();
    }
}

/* HSE 8 MHz -> PLL x9 -> SYSCLK 72 MHz; AHB /1, APB1 /2 (36 MHz), APB2 /1 (72 MHz);
 * flash 2 wait states (RM0008 3.3.3: 48 MHz < SYSCLK <= 72 MHz). */
static void SystemClock_Config(void)
{
    RCC_OscInitTypeDef osc = { 0 };
    RCC_ClkInitTypeDef clk = { 0 };

    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState = RCC_HSE_ON;
    osc.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
    osc.HSIState = RCC_HSI_ON;
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLMUL = RCC_PLL_MUL9;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
        Error_Handler();
    }

    clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                    RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV2;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2) != HAL_OK) {
        Error_Handler();
    }
}

void Error_Handler(void)
{
    __disable_irq();
    for (;;) {
        /* IWDG (Step B) resets the MCU from here; the bolt is LOCKED at boot. */
    }
}

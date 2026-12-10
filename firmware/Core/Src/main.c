/*
 * DualKey - main.c
 * Origin: own (SystemClock_Config follows the STM32CubeMX pattern; HAL is used
 *         only for the RCC clock tree here, proposal 5.2).
 * Purpose: start-up order and the foreground/background super-loop (proposal 7.1).
 * Requirements: NFR-7 (bolt LOCKED within 1 s after any reset), FR-10 (BOOT frame).
 *
 * Step A content: 72 MHz clock (checked), PC13 heartbeat, USART1 BOOT frame with
 * the reset cause. The remaining main-loop stages are marked TODO(step).
 */
#include "main.h"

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
#include "port_crc32.h"
#include "port_reset.h"
#include "port_time.h"
#include "port_uart.h"
#include "protocol.h"
#include "pwm_tim2.h"
#include "protocol_codes.h"
#include "servo.h"
#include "spi1.h"
#include "ssd1306.h"
#include "supply_mon.h"
#include "ui_text.h"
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

static void SystemClock_Config(void);
static void on_tick_10ms(void);

static void log_evt(const char *code, const char *id, const char *result);
static void handle_event(const event_t *ev);

static volatile uint8_t s_beat_div;
static event_queue_t s_events;

/* Step B bring-up behaviour (replaced by app/access_fsm in Step D):
 * exit button -> unlock, relock 5 s later; door edges are logged. */
static bool s_unlocked;
static bool s_adc_ok;
static uint32_t s_supply_mv;
static uint32_t s_relock_at_ms;

/* OLED: 1 KB frame buffer, flushed from the main loop only (never from an ISR). */
static oled_fb_t s_fb;
static bool s_oled_ok;
static uint8_t s_pin_n;            /* bring-up: COUNT of digits typed, never the digits */

static void show_pin_field(void);

/* RFID: polled from the main loop every 100 ms (FR-1). */
static bool s_rfid_ok;
static picc_uid_t s_card;          /* UID of the last accepted EV_CARD */
static uint32_t s_card_read_us;    /* REQA start -> valid UID (T-1) */
static card_dedup_t s_dedup;

static void rfid_poll(void);

int main(void)
{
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
    afio_init();
    s_adc_ok = adc1_init();   /* ADCPRE /6, calibration (bounded wait) */              /* SWJ_CFG = 010 before PB3/PB4 are touched */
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

    char frame[PROTO_MAX_LINE];
    const size_t n = proto_build_evt(frame, sizeof frame, port_time_ms(), EVT_BOOT,
                                     EVT_ID_NONE, proto_reset_cause_str(reset_cause));
    port_uart_write(frame, n);

    s_oled_ok = i2c1_init() && ssd1306_init(&s_fb);   /* ~25 ms, bounded by timeouts */
    if (s_oled_ok) {
        (void)fb_line(&s_fb, 0u, 2u, FB_ALIGN_CENTER, "DUALKEY");
        (void)fb_line(&s_fb, 3u, 1u, FB_ALIGN_CENTER, "READY");
        show_pin_field();
    }
    uint8_t rc_ver = 0u;
    s_rfid_ok = spi1_init() && mfrc522_init(&rc_ver);   /* ~55 ms (reset wait) */
#ifdef DUALKEY_DEMO_BSP
    {
        static const char hex[] = "0123456789ABCDEF";
        char t[] = "RC522 version 0x??\r\n";
        t[16] = hex[rc_ver >> 4];
        t[17] = hex[rc_ver & 0x0Fu];
        static const char none[] = "RC522 not found\r\n";
        if (s_rfid_ok) {
            port_uart_write(t, sizeof t - 1u);
        } else {
            port_uart_write(none, sizeof none - 1u);
        }
    }
#endif
#ifdef DUALKEY_DEMO_BSP
    if (!s_oled_ok) {
        static const char no_oled[] = "OLED not found\r\n";
        port_uart_write(no_oled, sizeof no_oled - 1u);
    }
#endif

#ifdef DUALKEY_DEMO_BSP
    {   /* Step B demo: CRC unit self-test against the host reference vector */
        static const uint32_t w = 0x12345678u;
        static const char ok[] = "CRC unit OK\r\n";
        static const char bad[] = "CRC unit FAIL\r\n";
        if (port_crc32_words(&w, 1u) == 0xDF8A8A2Bu) {
            port_uart_write(ok, sizeof ok - 1u);
        } else {
            port_uart_write(bad, sizeof bad - 1u);
        }
    }
#endif

    uint32_t next_adc_ms = port_time_ms();
    uint32_t next_rfid_ms = port_time_ms();
    for (;;) {
        /* TODO(step D): (1) drain event queue -> access FSM
         * (2) MFRC522 every 100 ms: first, so a card is handled in the same pass
         * (3) OLED: changed pages are flushed below
         * TODO(step D): (4) start DMA for pending log frames
         * (5) ADC every 1 s and (6) IWDG refresh: below
         */
        if (s_rfid_ok && ((int32_t)(port_time_ms() - next_rfid_ms) >= 0)) {   /* (2) */
            next_rfid_ms = port_time_ms() + CFG_RFID_POLL_MS;
            rfid_poll();
        }
        event_t ev;
        while (eq_pop(&s_events, &ev)) {
            handle_event(&ev);
        }
        if (s_adc_ok && ((int32_t)(port_time_ms() - next_adc_ms) >= 0)) {   /* (5) */
            next_adc_ms += CFG_ADC_PERIOD_MS;
            uint16_t raw = 0u;
            if (adc1_read_avg(8u, &raw)) {
                s_supply_mv = supply_raw_to_mv(raw);
                if (s_oled_ok) {
                    char v[24] = "5V ";
                    (void)proto_format_volts(&v[3], sizeof v - 3u, s_supply_mv);
                    (void)fb_line(&s_fb, 7u, 1u, FB_ALIGN_LEFT, v);
                }
#ifdef DUALKEY_DEMO_BSP
                char line[40] = "5V ";
                size_t k = 3u;
                k += proto_format_volts(&line[k], sizeof line - k, s_supply_mv);
                line[k++] = '\r';
                line[k++] = '\n';
                port_uart_write(line, k);   /* TEXT line, ignored by the CRC check */
#endif
            }
        }
        if (s_unlocked && ((int32_t)(port_time_ms() - s_relock_at_ms) >= 0)) {
            s_unlocked = false;
            servo_lock();
            led_green(false);
            led_red(true);
            log_evt(EVT_RELOCK, EVT_ID_NONE, RES_OK);
        }
        if (s_oled_ok && (s_fb.dirty != 0u)) {   /* (3) changed pages only, <= 24 ms */
            (void)ssd1306_flush(&s_fb);
        }
        iwdg_refresh();                       /* (6) */
        __WFI();                              /* (7) sleep until the next interrupt */
    }
}

static void log_evt(const char *code, const char *id, const char *result)
{
    char frame[PROTO_MAX_LINE];
    const size_t n = proto_build_evt(frame, sizeof frame, port_time_ms(), code, id, result);
    port_uart_write(frame, n);
}

static void handle_event(const event_t *ev)
{
    switch ((event_type_t)ev->type) {
    case EV_EXIT:
        servo_unlock();
        led_red(false);
        led_green(true);
        buzzer_play(BUZ_GRANT);
        s_unlocked = true;
        s_relock_at_ms = port_time_ms() + CFG_RELOCK_MS;
        log_evt(EVT_EXIT, EVT_ID_NONE, RES_OK);
        break;
    case EV_KEY:
        /* Step C bring-up: beep and a masked PIN field. The key value is a PIN digit:
         * never logged or shown (NFR-8); the FSM consumes it in Step D. */
        buzzer_play(BUZ_KEY);
#ifdef DUALKEY_DEMO_BSP
        {
            static const char k[] = "KEY\r\n";   /* that a key came, never which */
            (void)port_uart_write(k, sizeof k - 1u);
        }
#endif
        if ((ev->arg == (uint8_t)'*') || (ev->arg == (uint8_t)'#')) {
            s_pin_n = 0u;
        } else if ((ev->arg >= (uint8_t)'0') && (ev->arg <= (uint8_t)'9')) {
            s_pin_n = (s_pin_n >= CFG_PIN_DIGITS) ? 1u : (uint8_t)(s_pin_n + 1u);
        } else {
            /* A..D: admin keys, ignored in bring-up */
        }
        show_pin_field();
        break;
    case EV_CARD:
        /* Step C bring-up: beep + show the card. The FSM takes over in Step D. */
        buzzer_play(BUZ_KEY);
        {
            char id[16] = "CARD ";
            (void)proto_format_uid2(&id[5], sizeof id - 5u, s_card.b, s_card.len);
            (void)fb_line(&s_fb, 3u, 1u, FB_ALIGN_CENTER, id);
#ifdef DUALKEY_DEMO_BSP
            char t[64];
            size_t k = 0u;
            for (size_t i = 0u; id[i] != '\0'; i++) {
                t[k++] = id[i];
            }
            static const char s1[] = " len=";
            static const char s2[] = " read_us=";
            for (size_t i = 0u; s1[i] != '\0'; i++) {
                t[k++] = s1[i];
            }
            k += proto_format_u32(&t[k], sizeof t - k, s_card.len);
            for (size_t i = 0u; s2[i] != '\0'; i++) {
                t[k++] = s2[i];
            }
            k += proto_format_u32(&t[k], sizeof t - k, s_card_read_us);
            t[k++] = '\r';
            t[k++] = '\n';
            port_uart_write(t, k);   /* TEXT line for T-1 bring-up */
#endif
        }
        break;
    case EV_DOOR:
        log_evt(EVT_DOOR, EVT_ID_NONE, (ev->arg != 0u) ? RES_OPEN : RES_CLOSED);
        break;
    default:
        break;
    }
}

static void rfid_poll(void)
{
    picc_uid_t uid;
    const uint32_t t0 = ts_now_us();
    if (picc_read_uid(&uid) != PICC_OK) {
        return;                                /* no card (5 ms timeout) or error */
    }
    const uint32_t dt = ts_now_us() - t0;
    picc_halt();                               /* resting card is not read again */
    if (card_dedup_accept(&s_dedup, &uid, port_time_ms(), CFG_SAME_UID_IGNORE_MS)) {
        s_card = uid;
        s_card_read_us = dt;
        const event_t ev = { EV_CARD, 0u, 0u, port_time_ms() };
        (void)eq_push(&s_events, &ev);
    }
}

static void show_pin_field(void)
{
    if (s_oled_ok) {
        char f[16];
        (void)ui_pin_field(f, sizeof f, s_pin_n, (uint8_t)CFG_PIN_DIGITS);
        (void)fb_line(&s_fb, 5u, 1u, FB_ALIGN_CENTER, f);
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

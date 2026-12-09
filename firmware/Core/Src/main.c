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

#include "afio.h"
#include "buzzer.h"
#include "clock.h"
#include "config.h"
#include "gpio.h"
#include "leds.h"
#include "port_reset.h"
#include "port_time.h"
#include "port_uart.h"
#include "protocol.h"
#include "pwm_tim2.h"
#include "protocol_codes.h"
#include "servo.h"
#include "testpin.h"
#include "tick_tim3.h"
#include "ts_tim4.h"
#include "usart1.h"

#ifdef SIM_BUILD
#define BUILD_KIND "sim"
#else
#define BUILD_KIND "hw"
#endif

static void SystemClock_Config(void);
static void on_tick_10ms(void);

static volatile uint8_t s_beat_div;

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
    ts_tim4_init();           /* time base for t_ms, lock-outs, latency stamps */
    afio_init();              /* SWJ_CFG = 010 before PB3/PB4 are touched */
    gpio_heartbeat_init();    /* also enables the GPIOA/B/C + AFIO clocks */
    testpin_init();
    leds_init();
    led_red(true);            /* locked */
    pwm_tim2_init();
    buzzer_init();
    tick_tim3_init(on_tick_10ms);
    usart1_init();

    static const char banner[] = "DualKey fw " DUALKEY_FW_VERSION " (" BUILD_KIND ")\r\n";
    port_uart_write(banner, sizeof banner - 1u);

    char frame[PROTO_MAX_LINE];
    const size_t n = proto_build_evt(frame, sizeof frame, port_time_ms(), EVT_BOOT,
                                     EVT_ID_NONE, proto_reset_cause_str(reset_cause));
    port_uart_write(frame, n);

    for (;;) {
        /* TODO(step D): (1) drain event queue -> access FSM
         * TODO(step C): (2) every 100 ms poll MFRC522
         * TODO(step C): (3) redraw changed OLED pages
         * TODO(step D): (4) start DMA for pending log frames
         * TODO(step D): (5) every 1 s read ADC
         * TODO(step B): (6) refresh IWDG                                   */
        __WFI();                              /* (7) sleep until the next interrupt */
    }
}

/* TIM3 ISR context, every 10 ms (NVIC prio 2). Keep short. */
static void on_tick_10ms(void)
{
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

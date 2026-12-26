/*
 * DualKey - i2c1.c
 * Origin: own (HAL-based init equivalent to STM32CubeMX MX_I2C1_Init; bus recovery
 *         is own register-level GPIO code through bsp/gpio).
 * Purpose: I2C1 400 kHz, PB6 SCL / PB7 SDA, blocking writes for the SSD1306.
 *          HAL is allowed here: I2C1 init + byte transfer (proposal 5.2).
 * Requirements: FR-6, T-7.
 *
 * Fast mode, duty 2: CCR = PCLK1 / (3 x 400 kHz) = 36 MHz / 1.2 MHz = 30 -> exactly
 * 400 kHz (RM0008 26.6.8). TRISE = 36 MHz x 300 ns + 1 = 11 (set by HAL).
 * Bus recovery: a reset in the middle of a read can leave a slave holding SDA low, and
 * the F1 I2C then reports BUSY forever (ES096 2.13.7). Before handing the pins to the
 * peripheral they are driven as open-drain GPIO: up to 9 SCL pulses until SDA is
 * released, then a STOP. If BUSY is still set after init, CR1.SWRST resets the block.
 * Timeout per write: 128 data bytes = 1161 bit times = 2.9 ms at 400 kHz. 25 ms also
 * covers a bus that runs at 100 kHz (11.6 ms): Wokwi clocks I2C at ~96 kHz whatever
 * CCR says (measured from its VCD, 94 us per byte). A missing display NACKs the address
 * at once, so the timeout only matters if a slave stretches or the bus hangs.
 * SIM_BUILD: same code (Wokwi models I2C1 and the SSD1306).
 */
#include "i2c1.h"

#include "config.h"
#include "gpio.h"
#include "main.h"
#include "ts_tim4.h"

#define I2C1_HZ          400000u
#define I2C1_TIMEOUT_MS  25u
#define I2C_SCL_PIN      6u
#define I2C_SDA_PIN      7u
#define I2C_HALF_US      5u      /* 100 kHz bit-bang during recovery */

static I2C_HandleTypeDef s_hi2c1;

static void bus_recover(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;
    (void)RCC->APB2ENR;
    gpio_set(GPIOB, I2C_SCL_PIN);
    gpio_set(GPIOB, I2C_SDA_PIN);
    gpio_pin_cfg(GPIOB, I2C_SCL_PIN, GPIO_CFG_OUT_OD_2MHZ);
    gpio_pin_cfg(GPIOB, I2C_SDA_PIN, GPIO_CFG_OUT_OD_2MHZ);
    ts_delay_us(I2C_HALF_US);
    for (uint32_t i = 0u; (i < 9u) && (gpio_read(GPIOB, I2C_SDA_PIN) == 0u); i++) {
        gpio_clr(GPIOB, I2C_SCL_PIN);
        ts_delay_us(I2C_HALF_US);
        gpio_set(GPIOB, I2C_SCL_PIN);
        ts_delay_us(I2C_HALF_US);
    }
    /* STOP: SDA low -> high while SCL is high */
    gpio_clr(GPIOB, I2C_SDA_PIN);
    ts_delay_us(I2C_HALF_US);
    gpio_set(GPIOB, I2C_SDA_PIN);
    ts_delay_us(I2C_HALF_US);
}

static bool hal_init(void)
{
    s_hi2c1.Instance = I2C1;
    s_hi2c1.Init.ClockSpeed = I2C1_HZ;
    s_hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
    s_hi2c1.Init.OwnAddress1 = 0u;
    s_hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    s_hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    s_hi2c1.Init.OwnAddress2 = 0u;
    s_hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    s_hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    return HAL_I2C_Init(&s_hi2c1) == HAL_OK;
}

bool i2c1_init(void)
{
    bus_recover();
    if (!hal_init()) {
        return false;
    }
    if ((I2C1->SR2 & I2C_SR2_BUSY) != 0u) {
        I2C1->CR1 |= I2C_CR1_SWRST;
        I2C1->CR1 &= ~I2C_CR1_SWRST;
        if (!hal_init()) {
            return false;
        }
    }
    return (I2C1->SR2 & I2C_SR2_BUSY) == 0u;
}

bool i2c1_write(uint8_t addr7, uint8_t ctrl, const uint8_t *data, uint16_t n)
{
    /* Mem_Write sends ctrl as the 8-bit "memory address": exactly the SSD1306 control
     * byte (0x00 commands, 0x40 data) followed by the payload in one transaction. */
    return HAL_I2C_Mem_Write(&s_hi2c1, (uint16_t)(addr7 << 1), ctrl, I2C_MEMADD_SIZE_8BIT,
                             (uint8_t *)(uintptr_t)data, n, I2C1_TIMEOUT_MS) == HAL_OK;
}

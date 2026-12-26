/*
 * DualKey - stm32f1xx_hal_msp.c
 * Origin: own (structure follows STM32CubeMX-generated MSP code).
 * Purpose: HAL MSP callbacks: peripheral clocks and pin muxing for the
 *          HAL-initialised peripherals only (USART1, I2C1, SPI1).
 *          HAL_GPIO_Init is allowed ONLY here (CubeMX init boilerplate).
 *          The AFIO SWJ remap is NOT done here: it is register-level in bsp/afio.c.
 */
#include "main.h"

void HAL_MspInit(void)
{
    __HAL_RCC_AFIO_CLK_ENABLE();
    __HAL_RCC_PWR_CLK_ENABLE();
}

void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1) {
        GPIO_InitTypeDef gpio = { 0 };

        __HAL_RCC_USART1_CLK_ENABLE();
        __HAL_RCC_GPIOA_CLK_ENABLE();

        /* PA9 USART1_TX: alternate function push-pull */
        gpio.Pin = GPIO_PIN_9;
        gpio.Mode = GPIO_MODE_AF_PP;
        gpio.Speed = GPIO_SPEED_FREQ_HIGH;
        HAL_GPIO_Init(GPIOA, &gpio);

        /* PA10 USART1_RX: input, pull-up keeps the line idle-high if unplugged */
        gpio.Pin = GPIO_PIN_10;
        gpio.Mode = GPIO_MODE_INPUT;
        gpio.Pull = GPIO_PULLUP;
        HAL_GPIO_Init(GPIOA, &gpio);
    }
}

void HAL_UART_MspDeInit(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1) {
        __HAL_RCC_USART1_CLK_DISABLE();
        HAL_GPIO_DeInit(GPIOA, GPIO_PIN_9 | GPIO_PIN_10);
    }
}

void HAL_I2C_MspInit(I2C_HandleTypeDef *hi2c)
{
    if (hi2c->Instance == I2C1) {
        GPIO_InitTypeDef gpio = { 0 };

        /* Pins first, then the I2C clock (CubeMX order for F1, see ES096 2.13.7). */
        __HAL_RCC_GPIOB_CLK_ENABLE();
        /* PB6 SCL, PB7 SDA: alternate function open-drain, no remap (AFIO_MAPR.I2C1_REMAP = 0).
         * The module has 4.7 k pull-ups to 3.3 V. */
        gpio.Pin = GPIO_PIN_6 | GPIO_PIN_7;
        gpio.Mode = GPIO_MODE_AF_OD;
        gpio.Speed = GPIO_SPEED_FREQ_HIGH;
        HAL_GPIO_Init(GPIOB, &gpio);

        __HAL_RCC_I2C1_CLK_ENABLE();
        __HAL_RCC_I2C1_FORCE_RESET();
        __HAL_RCC_I2C1_RELEASE_RESET();
    }
}

void HAL_I2C_MspDeInit(I2C_HandleTypeDef *hi2c)
{
    if (hi2c->Instance == I2C1) {
        __HAL_RCC_I2C1_CLK_DISABLE();
        HAL_GPIO_DeInit(GPIOB, GPIO_PIN_6 | GPIO_PIN_7);
    }
}

void HAL_SPI_MspInit(SPI_HandleTypeDef *hspi)
{
    if (hspi->Instance == SPI1) {
        GPIO_InitTypeDef gpio = { 0 };

        __HAL_RCC_SPI1_CLK_ENABLE();
        __HAL_RCC_GPIOA_CLK_ENABLE();

        /* PA5 SCK, PA7 MOSI: alternate function push-pull (no remap) */
        gpio.Pin = GPIO_PIN_5 | GPIO_PIN_7;
        gpio.Mode = GPIO_MODE_AF_PP;
        gpio.Speed = GPIO_SPEED_FREQ_HIGH;
        HAL_GPIO_Init(GPIOA, &gpio);

        /* PA6 MISO: input; pull-up keeps it defined when the reader is unplugged
         * (reads then return 0xFF -> "no reader"). RM0008 table 25: master MISO =
         * input floating / input pull-up.
         * SIM_BUILD: Wokwi routes the pin to SPI1's receiver only in AF mode (seen in
         * its VCD: the MFRC522 drove 0x92 on MISO while DR read 0x00 with the pin as
         * input). AF push-pull is NOT used on hardware: it could drive against the
         * reader's MISO. Documented in docs/architecture.md D1. */
        gpio.Pin = GPIO_PIN_6;
#ifdef SIM_BUILD
        gpio.Mode = GPIO_MODE_AF_PP;
#else
        gpio.Mode = GPIO_MODE_INPUT;
        gpio.Pull = GPIO_PULLUP;
#endif
        HAL_GPIO_Init(GPIOA, &gpio);
        /* PA4 NSS: software NSS, configured register-level in Core/Src/spi1.c */
    }
}

void HAL_SPI_MspDeInit(SPI_HandleTypeDef *hspi)
{
    if (hspi->Instance == SPI1) {
        __HAL_RCC_SPI1_CLK_DISABLE();
        HAL_GPIO_DeInit(GPIOA, GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7);
    }
}

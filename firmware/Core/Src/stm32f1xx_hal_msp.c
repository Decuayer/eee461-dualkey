/*
 * DualKey - stm32f1xx_hal_msp.c
 * Origin: own (structure follows STM32CubeMX-generated MSP code).
 * Purpose: HAL MSP callbacks: peripheral clocks and pin muxing for the
 *          HAL-initialised peripherals only (USART1 now; SPI1, I2C1 later).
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

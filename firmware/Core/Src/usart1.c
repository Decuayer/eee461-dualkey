/*
 * DualKey - usart1.c
 * Origin: own (HAL-based init equivalent to STM32CubeMX MX_USART1_UART_Init).
 * Purpose: USART1 115200 8N1 for the PC logger, and the port_uart.h backend.
 *          HAL is allowed here: USART1 init + byte transfer (proposal 5.2).
 * Requirements: FR-10 (115200 bit/s, 8N1).
 *
 * HAL is used for the init only. TX (DMA1 Ch4 / TXE) and RX (RXNE) are register-level
 * in bsp/usart1_io.c.
 */
#include "usart1.h"

#include "config.h"
#include "main.h"

UART_HandleTypeDef huart1;

void usart1_init(void)
{
    huart1.Instance = USART1;
    huart1.Init.BaudRate = CFG_UART_BAUD;
    huart1.Init.WordLength = UART_WORDLENGTH_8B;
    huart1.Init.StopBits = UART_STOPBITS_1;
    huart1.Init.Parity = UART_PARITY_NONE;
    huart1.Init.Mode = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart1) != HAL_OK) {
        Error_Handler();
    }
}

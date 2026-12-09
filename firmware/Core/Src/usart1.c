/*
 * DualKey - usart1.c
 * Origin: own (HAL-based init equivalent to STM32CubeMX MX_USART1_UART_Init).
 * Purpose: USART1 115200 8N1 for the PC logger, and the port_uart.h backend.
 *          HAL is allowed here: USART1 init + byte transfer (proposal 5.2).
 * Requirements: FR-10 (115200 bit/s, 8N1).
 *
 * Step A: blocking HAL_UART_Transmit. Later steps replace the TX path with
 * register-level DMA1 Ch4 (hardware) / TXE interrupt (SIM_BUILD).
 */
#include "usart1.h"

#include "config.h"
#include "main.h"
#include "port_uart.h"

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

void port_uart_write(const char *data, size_t len)
{
    /* 48-byte frame = 4.2 ms at 115200; 20 ms timeout covers the longest frame
     * (128 B = 11.1 ms). Larger writes are split so Size fits in uint16_t. */
    while (len > 0u) {
        const uint16_t chunk = (len > 128u) ? 128u : (uint16_t)len;
        (void)HAL_UART_Transmit(&huart1, (const uint8_t *)data, chunk, 20u);
        data += chunk;
        len -= chunk;
    }
}

/*
 * DualKey - usart1.h
 * Origin: own.
 * Purpose: USART1 (PC link, PA9 TX / PA10 RX, 115200 8N1) initialisation by HAL.
 */
#ifndef DUALKEY_USART1_H
#define DUALKEY_USART1_H

#include "stm32f1xx_hal.h"

extern UART_HandleTypeDef huart1;

void usart1_init(void);

#endif /* DUALKEY_USART1_H */

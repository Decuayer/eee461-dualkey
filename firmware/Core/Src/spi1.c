/*
 * DualKey - spi1.c
 * Origin: own (HAL-based init equivalent to STM32CubeMX MX_SPI1_Init; NSS is own
 *         register-level GPIO code through bsp/gpio).
 * Purpose: SPI1 mode 0, MSB first, 8 bit, PCLK2 / 16 = 4.5 Mbit/s (MFRC522 max 10).
 *          HAL is allowed here: SPI1 init + byte transfer (proposal 5.2).
 * Requirements: FR-1, T-1.
 *
 * Pins: PA5 SCK, PA7 MOSI (AF push-pull), PA6 MISO (input) in the MSP; PA4 NSS is a
 * plain push-pull output driven here (software NSS, SSM = SSI = 1 via NSS_SOFT).
 * A 2-byte register access takes 3.6 us on the wire; 2 ms timeout per transfer.
 */
#include "spi1.h"

#include "gpio.h"
#include "main.h"

#define SPI1_NSS_PIN     4u
#define SPI1_TIMEOUT_MS  2u

static SPI_HandleTypeDef s_hspi1;

bool spi1_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
    (void)RCC->APB2ENR;
    gpio_set(GPIOA, SPI1_NSS_PIN);                       /* deselected before output */
    gpio_pin_cfg(GPIOA, SPI1_NSS_PIN, GPIO_CFG_OUT_PP_2MHZ);

    s_hspi1.Instance = SPI1;
    s_hspi1.Init.Mode = SPI_MODE_MASTER;
    s_hspi1.Init.Direction = SPI_DIRECTION_2LINES;
    s_hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
    s_hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;         /* mode 0 */
    s_hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
    s_hspi1.Init.NSS = SPI_NSS_SOFT;
    s_hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16;
    s_hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
    s_hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
    s_hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
    s_hspi1.Init.CRCPolynomial = 7u;
    return HAL_SPI_Init(&s_hspi1) == HAL_OK;
}

bool spi1_xfer(const uint8_t *tx, uint8_t *rx, uint16_t n)
{
    uint8_t dummy[4];
    gpio_clr(GPIOA, SPI1_NSS_PIN);
    HAL_StatusTypeDef st;
    if (rx != NULL) {
        st = HAL_SPI_TransmitReceive(&s_hspi1, (uint8_t *)(uintptr_t)tx, rx, n, SPI1_TIMEOUT_MS);
    } else if (n <= sizeof dummy) {
        st = HAL_SPI_TransmitReceive(&s_hspi1, (uint8_t *)(uintptr_t)tx, dummy, n, SPI1_TIMEOUT_MS);
    } else {
        st = HAL_SPI_Transmit(&s_hspi1, (uint8_t *)(uintptr_t)tx, n, SPI1_TIMEOUT_MS);
    }
    gpio_set(GPIOA, SPI1_NSS_PIN);
    return st == HAL_OK;
}

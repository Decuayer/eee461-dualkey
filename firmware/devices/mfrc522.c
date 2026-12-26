/*
 * DualKey - mfrc522.c
 * Origin: own (register map and command set from the NXP MFRC522 datasheet Rev 3.9,
 *         sections 8.1.2 SPI, 9 registers, 10 commands; miguelbalboa/rfid read as a
 *         reference for the init order only, no code copied).
 * Purpose: MFRC522 driver: implements port_pcd_transceive() with the Transceive
 *          command and the internal timer as the no-card timeout.
 * Requirements: FR-1, T-1.
 *
 * SPI address byte (8.1.2.3): bit 7 = 1 read / 0 write, bits 6..1 = register, bit 0 = 0.
 * Timer (9.3.3.10): f = 13.56 MHz / (2 * TPrescaler + 1), TPrescaler = 0x0A9 = 169
 * -> 40 kHz (25 us); TReload = 200 -> 5.0 ms, started automatically at the end of
 * each transmission (TAuto). No card -> TimerIRq after 5 ms = PCD_TIMEOUT
 * (proposal 7.3: "the reader's internal timeout, which is set to 5 ms").
 * Every wait is also bounded by TIM4 time so a missing reader cannot hang the loop.
 */
#include "mfrc522.h"

#include <stddef.h>

#include "gpio.h"
#include "port_pcd.h"
#include "spi1.h"
#include "stm32f1xx.h"
#include "ts_tim4.h"

/* registers (datasheet table 20) */
#define REG_COMMAND     0x01u
#define REG_COMIRQ      0x04u
#define REG_ERROR       0x06u
#define REG_FIFODATA    0x09u
#define REG_FIFOLEVEL   0x0Au
#define REG_CONTROL     0x0Cu
#define REG_BITFRAMING  0x0Du
#define REG_COLL        0x0Eu
#define REG_MODE        0x11u
#define REG_TXMODE      0x12u
#define REG_RXMODE      0x13u
#define REG_TXCONTROL   0x14u
#define REG_TXASK       0x15u
#define REG_RFCFG       0x26u
#define REG_TMODE       0x2Au
#define REG_TPRESCALER  0x2Bu
#define REG_TRELOADH    0x2Cu
#define REG_TRELOADL    0x2Du
#define REG_VERSION     0x37u

/* commands (table 149) */
#define CMD_IDLE        0x00u
#define CMD_TRANSCEIVE  0x0Cu
#define CMD_SOFTRESET   0x0Fu

#define CMD_POWERDOWN   0x10u   /* CommandReg bit 4 */
#define IRQ_RX          0x20u
#define IRQ_IDLE        0x10u
#define IRQ_TIMER       0x01u
#define ERR_PROTO_MASK  0x13u   /* BufferOvfl | ParityErr | ProtocolErr */
#define ERR_COLL        0x08u
#define BF_STARTSEND    0x80u
#define FIFO_FLUSH      0x80u

#define RC_RST_PIN      0u      /* PB0 */
#define RC_WAIT_US      20000u  /* >> 5 ms timer + 64 bytes on air */
#define RC_FIFO_SIZE    64u

static bool s_bus_ok = true;

static void wr(uint8_t reg, uint8_t val)
{
    const uint8_t tx[2] = { (uint8_t)((reg << 1) & 0x7Eu), val };
    if (!spi1_xfer(tx, NULL, 2u)) {
        s_bus_ok = false;
    }
}

static uint8_t rd(uint8_t reg)
{
    const uint8_t tx[2] = { (uint8_t)(0x80u | ((reg << 1) & 0x7Eu)), 0x00u };
    uint8_t rx[2] = { 0u, 0u };
    if (!spi1_xfer(tx, rx, 2u)) {
        s_bus_ok = false;
    }
    return rx[1];
}

/* FIFO burst read (datasheet 8.1.2.1, table 7): MOSI = addr, addr, ..., addr, 0x00;
 * MISO byte i+1 = the i-th FIFO byte. One NSS frame for the whole response instead of
 * n frames. (Also what the Wokwi MFRC522 model needs: with one 2-byte frame per FIFO
 * byte it popped two bytes per read and the UID came back as bytes 0, 2, 4.) */
static void rd_fifo(uint8_t *dst, uint8_t n)
{
    uint8_t tx[RC_FIFO_SIZE + 1u];
    uint8_t rx[RC_FIFO_SIZE + 1u];
    const uint8_t a = (uint8_t)(0x80u | ((REG_FIFODATA << 1) & 0x7Eu));
    for (uint8_t i = 0u; i < n; i++) {
        tx[i] = a;
    }
    tx[n] = 0x00u;
    if (!spi1_xfer(tx, rx, (uint16_t)(n + 1u))) {
        s_bus_ok = false;
    }
    for (uint8_t i = 0u; i < n; i++) {
        dst[i] = rx[i + 1u];
    }
}

bool mfrc522_init(uint8_t *version)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;
    (void)RCC->APB2ENR;
    gpio_clr(GPIOB, RC_RST_PIN);
    gpio_pin_cfg(GPIOB, RC_RST_PIN, GPIO_CFG_OUT_PP_2MHZ);
    ts_delay_us(100u);                       /* hard reset: NRSTPD low > 100 ns */
    gpio_set(GPIOB, RC_RST_PIN);
    ts_delay_us(50000u);                     /* oscillator start-up, generous */

    s_bus_ok = true;
    wr(REG_COMMAND, CMD_SOFTRESET);
    const uint32_t t0 = ts_now_us();
    while ((rd(REG_COMMAND) & CMD_POWERDOWN) != 0u) {
        if ((uint32_t)(ts_now_us() - t0) > 50000u) {
            return false;
        }
    }

    const uint8_t v = rd(REG_VERSION);
    *version = v;
    if (!s_bus_ok || (v == 0x00u) || (v == 0xFFu)) {
        return false;
    }

    wr(REG_TXMODE, 0x00u);                   /* 106 kbit/s, TX CRC off (done in sw) */
    wr(REG_RXMODE, 0x00u);                   /* RX CRC off: SAK CRC checked in sw   */
    wr(REG_TMODE, 0x80u);                    /* TAuto, TPrescaler_Hi = 0            */
    wr(REG_TPRESCALER, 0xA9u);               /* 25 us per tick                      */
    wr(REG_TRELOADH, 0x00u);
    wr(REG_TRELOADL, 200u);                  /* 5.0 ms                              */
    wr(REG_TXASK, 0x40u);                    /* Force100ASK (type A)                */
    wr(REG_MODE, 0x3Du);                     /* TxWaitRF, PolMFin, CRC preset 6363h */
    wr(REG_RFCFG, 0x70u);                    /* RxGain 48 dB, for the >= 3 cm target */
    wr(REG_COLL, 0x80u);                     /* ValuesAfterColl (reset value)       */
    wr(REG_TXCONTROL, (uint8_t)(rd(REG_TXCONTROL) | 0x03u));   /* TX1/TX2 antenna on */
    return s_bus_ok;
}

pcd_status_t port_pcd_transceive(const uint8_t *tx, uint8_t tx_len, uint8_t tx_last_bits,
                                 uint8_t *rx, uint8_t rx_cap, uint8_t *rx_len)
{
    *rx_len = 0u;
    if ((tx_len == 0u) || (tx_len > RC_FIFO_SIZE)) {
        return PCD_ERROR;
    }
    s_bus_ok = true;
    const uint8_t framing = (uint8_t)(tx_last_bits & 0x07u);

    wr(REG_COMMAND, CMD_IDLE);
    wr(REG_COMIRQ, 0x7Fu);                   /* clear all IRQ bits (Set1 = 0) */
    wr(REG_FIFOLEVEL, FIFO_FLUSH);
    for (uint8_t i = 0u; i < tx_len; i++) {
        wr(REG_FIFODATA, tx[i]);
    }
    wr(REG_BITFRAMING, framing);
    wr(REG_COMMAND, CMD_TRANSCEIVE);
    wr(REG_BITFRAMING, (uint8_t)(framing | BF_STARTSEND));

    pcd_status_t st = PCD_OK;
    const uint32_t t0 = ts_now_us();
    for (;;) {
        const uint8_t irq = rd(REG_COMIRQ);
        if ((irq & (IRQ_RX | IRQ_IDLE)) != 0u) {
            break;
        }
        if ((irq & IRQ_TIMER) != 0u) {
            st = PCD_TIMEOUT;
            break;
        }
        if (!s_bus_ok || ((uint32_t)(ts_now_us() - t0) > RC_WAIT_US)) {
            st = PCD_ERROR;
            break;
        }
    }
    wr(REG_BITFRAMING, framing);             /* StartSend off */
    wr(REG_COMMAND, CMD_IDLE);
    if (st != PCD_OK) {
        return st;
    }

    const uint8_t err = rd(REG_ERROR);
    if ((err & ERR_COLL) != 0u) {
        return PCD_COLLISION;
    }
    if ((err & ERR_PROTO_MASK) != 0u) {
        return PCD_ERROR;
    }
    const uint8_t n = (uint8_t)(rd(REG_FIFOLEVEL) & 0x7Fu);
    uint8_t take = (n < rx_cap) ? n : rx_cap;
    if (take > RC_FIFO_SIZE) {
        take = RC_FIFO_SIZE;
    }
    if (take > 0u) {
        rd_fifo(rx, take);
    }
    *rx_len = n;
    return s_bus_ok ? PCD_OK : PCD_ERROR;
}

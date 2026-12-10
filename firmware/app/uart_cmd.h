/*
 * DualKey - uart_cmd.h
 * Origin: own.
 * Purpose: admin commands over USART1 (proposal 7.5): parse one received line, run
 *          ADD / DEL / LIST / HANG against the user table, build the ACK/NAK reply.
 * Requirements: FR-9 (UART enrolment in admin mode), FR-10, NFR-6 (T-19 hang command),
 *               NFR-8 (the PIN is hashed at once and wiped, never echoed).
 *
 * Commands are accepted only while the FSM is in ADMIN (master card + master PIN);
 * outside it every well-formed command gets $NAK,NOT_ADMIN. Checks, in this order:
 * line too long -> TOO_LONG, frame/CRC -> CRC or SYNTAX, not ADMIN -> NOT_ADMIN,
 * command fields -> SYNTAX, user table -> FULL / DUP / RANGE / MASTER / FLASH.
 */
#ifndef DUALKEY_UART_CMD_H
#define DUALKEY_UART_CMD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "user_store.h"

typedef enum {
    UCMD_NONE = 0,       /* NAK sent, nothing changed            */
    UCMD_ENROLLED,       /* user added at idx                    */
    UCMD_DELETED,        /* user idx deleted                     */
    UCMD_LISTED,         /* LIST answered                        */
    UCMD_HANG,           /* T-19: caller stops feeding the IWDG  */
} ucmd_action_t;

typedef struct {
    ucmd_action_t action;
    uint8_t       idx;
} ucmd_result_t;

/* Handle one line (without CR/LF). too_long: the RX assembler dropped bytes of it.
 * entropy: any changing value (TIM4 us, ADC noise) for the new user's salt.
 * Writes the complete reply frame "$ACK,...*CC\r\n" / "$NAK,...*CC\r\n" to reply and
 * returns its length (0 only if cap is too small). */
size_t ucmd_handle(const char *line, size_t len, bool too_long, bool admin,
                   user_store_t *us, uint32_t entropy,
                   char *reply, size_t cap, ucmd_result_t *res);

/* "9A3F0102" -> bytes; 8 or 14 hex digits (4 or 7 bytes), either case. */
bool ucmd_parse_uid(const char *hex, uint8_t *uid, uint8_t *uid_len);

/* "0".."19" or "U00".."U19" -> index. */
bool ucmd_parse_index(const char *s, uint8_t *idx);

#endif /* DUALKEY_UART_CMD_H */

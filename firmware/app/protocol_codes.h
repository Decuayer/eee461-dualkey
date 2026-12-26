/*
 * DualKey - protocol_codes.h
 * Origin: own.
 * Purpose: the ONE definition of every UART event code, id form, result and
 *          NAK error (proposal 7.5). Documented in docs/protocol.md; mirrored by
 *          tools/logger/fake_dualkey.py. Change all three together.
 * Requirements: FR-10, NFR-8 (no field other than t_ms may be a bare 4-digit number).
 */
#ifndef DUALKEY_PROTOCOL_CODES_H
#define DUALKEY_PROTOCOL_CODES_H

/* ---- $EVT,<t_ms>,<code>,<id>,<result>*CC --------------------------------- */

/* id field */
#define EVT_ID_NONE        "-"      /* event not tied to a user/card            */
#define EVT_ID_USER_PREFIX "U"      /* U00..U19, user index                     */
#define EVT_ID_UID_PREFIX  "UID:"   /* unknown card: first 2 UID bytes, UID:9A3F */

/* code / result pairs */
#define EVT_BOOT            "BOOT"     /* id "-"; result = reset cause:          */
#define   RES_RST_POR       "POR"      /*   power-on / brown-out (RCC_CSR PORRSTF)*/
#define   RES_RST_PIN       "PIN"      /*   NRST pin                (PINRSTF)     */
#define   RES_RST_SFT       "SFT"      /*   software reset          (SFTRSTF)     */
#define   RES_RST_IWDG      "IWDG"     /*   independent watchdog    (IWDGRSTF)    */
#define   RES_RST_WWDG      "WWDG"     /*   window watchdog         (WWDGRSTF)    */
#define   RES_RST_LPWR      "LPWR"     /*   low-power reset         (LPWRRSTF)    */
#define   RES_RST_UNKNOWN   "UNK"      /*   no flag set                           */

#define EVT_GRANT           "GRANT"    /* id Uxx;  result OK                     */
#define EVT_DENY            "DENY"     /* id Uxx or UID:xxxx; result:            */
#define   RES_BAD_PIN       "BAD_PIN"
#define   RES_UNKNOWN_CARD  "UNKNOWN_CARD"
#define   RES_TIMEOUT       "TIMEOUT"  /*   PIN entry timed out (10 s)            */
#define   RES_CANCEL        "CANCEL"   /*   '*' pressed during PIN entry          */
#define EVT_LOCKOUT         "LOCKOUT"  /* id Uxx;  result START / END            */
#define   RES_START         "START"
#define   RES_END           "END"
#define EVT_EXIT            "EXIT"     /* id "-";  result OK (exit button)       */
#define EVT_DOOR            "DOOR"     /* id "-";  result OPEN / CLOSED          */
#define   RES_OPEN          "OPEN"
#define   RES_CLOSED        "CLOSED"
#define EVT_ALARM           "ALARM"    /* id "-";  result DOOR_OPEN / CLEAR      */
#define   RES_DOOR_OPEN     "DOOR_OPEN"
#define   RES_CLEAR         "CLEAR"
#define EVT_RELOCK          "RELOCK"   /* id "-";  result OK                     */
#define EVT_VLOW            "VLOW"     /* id "-";  result e.g. 4.42V (never mV)  */
#define EVT_VOK             "VOK"      /* id "-";  supply back above 4.6 V       */
#define EVT_ADMIN           "ADMIN"    /* id Uxx (master); result ENTER/EXIT/TIMEOUT */
#define   RES_ENTER         "ENTER"
#define   RES_EXIT          "EXIT"
#define EVT_ENROL           "ENROL"    /* id Uxx (new); result OK                */
#define EVT_DELETE          "DELETE"   /* id Uxx;  result OK                     */
#define EVT_STORE           "STORE"    /* id "-";  result PAGE_A / PAGE_B / EMPTY / CRC_FAIL */
#define   RES_STORE_PAGE_A   "PAGE_A"
#define   RES_STORE_PAGE_B   "PAGE_B"
#define   RES_STORE_EMPTY    "EMPTY"
#define   RES_STORE_CRC_FAIL "CRC_FAIL"
#define EVT_TXOVF           "TXOVF"    /* id "-";  result DROP:<n> (frames lost) */
#define   RES_DROP_PREFIX   "DROP:"    /*   followed by the count                 */
#define EVT_KEY             "KEY"      /* T-2 KEYLOG test build only: id "-"; result K0..K9,
                                          KA..KD, KSTAR, KHASH. Never in other builds (NFR-8) */
#define RES_OK              "OK"

/* ---- Admin commands (PC -> MCU), accepted only in ADMIN state ------------ */
#define CMD_TYPE            "CMD"
#define CMD_ADD             "ADD"      /* $CMD,ADD,<uid_hex>,<pin>*CC            */
#define CMD_DEL             "DEL"      /* $CMD,DEL,<idx>*CC  (idx 0..19 or U05)  */
#define CMD_LIST            "LIST"     /* $CMD,LIST*CC                            */
#define CMD_HANG            "HANG"     /* $CMD,HANG*CC  T-19: stop feeding the IWDG */

/* ---- Replies --------------------------------------------------------------
 * $ACK,ADD,Uxx*CC   $ACK,DEL,Uxx*CC   $ACK,LIST,<n>,Uxx,Uyy,...*CC
 * $NAK,<err>*CC                                                          */
#define REPLY_ACK           "ACK"
#define REPLY_NAK           "NAK"
#define NAK_CRC             "CRC"      /* CRC-8 mismatch                          */
#define NAK_SYNTAX          "SYNTAX"   /* malformed frame / unknown command       */
#define NAK_NOT_ADMIN       "NOT_ADMIN"/* command outside ADMIN state             */
#define NAK_FULL            "FULL"     /* 20 users already                        */
#define NAK_DUP             "DUP"      /* UID already enrolled                    */
#define NAK_RANGE           "RANGE"    /* index out of range / no such user       */
#define NAK_MASTER          "MASTER"   /* DEL of a master user (keeps admin access) */
#define NAK_FLASH           "FLASH"    /* flash program / verify failed           */
#define NAK_TOO_LONG        "TOO_LONG" /* line longer than the RX buffer          */

#endif /* DUALKEY_PROTOCOL_CODES_H */

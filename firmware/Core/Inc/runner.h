/*
 * DualKey - runner.h
 * Origin: own.
 * Purpose: interface between the start-up/super-loop (main.c) and the behaviour on top:
 *          Core/Src/app_run.c (access control application) or Core/Src/demo_bsp.c
 *          (bring-up behaviour of the Step B/C checklists, DUALKEY_DEMO_BSP presets).
 *          CMake links exactly one of them.
 * Requirements: proposal 7.1 (super-loop stages).
 *
 * All functions run in the main loop, never in an ISR.
 */
#ifndef DUALKEY_RUNNER_H
#define DUALKEY_RUNNER_H

#include <stdbool.h>
#include <stdint.h>

#include "event_queue.h"
#include "iso14443a.h"
#include "oled_fb.h"

/* After all drivers are up and the BOOT frame is queued. fb is always valid (drawing
 * without a display is harmless). rc_ver: MFRC522 VersionReg, 0 if not read. */
void runner_init(oled_fb_t *fb, bool oled_ok, bool rfid_ok, uint8_t rc_ver);
void runner_event(const event_t *ev);                          /* key, exit, door, line */
void runner_card(const picc_uid_t *uid, uint32_t read_us);     /* new card, 2 s filtered */
void runner_supply(uint32_t mv);                               /* once per second        */
void runner_poll(void);                /* every pass: timeouts, outputs, drawing into fb */
void runner_redraw(void);              /* the display was re-initialised: fb is blank    */
bool runner_display_on(void);          /* false: blank the idle OLED                     */

/* Helpers provided by main.c */
void log_evt(const char *code, const char *id, const char *result);
void log_text(const char *line);       /* plain line, CR LF appended; ignored by the logger CRC */

#endif /* DUALKEY_RUNNER_H */

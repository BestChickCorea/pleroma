/* SPDX-License-Identifier: MPL-2.0 */
/* Pleroma: the app's half of the contract with fm1-base (base/include/plat.h). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "PLEROMA"
#ifndef APP_VERSION                      /* the one place for the version. X.Y.Z, or X.Y.Z-beta, is a release; -dev is not */
#define APP_VERSION "0.5.2-beta"
#endif
#define APP_SPLASH_RGB RGB(126, 232, 160)
#define APP_BLOCK 128u                   /* 2.9 ms, the engine's block */
#define APP_OVERLOAD
#define APP_BATTERY_RAW
#define APP_SYSEX                        /* the controls over USB (remote.inc) */
#define APP_TOUCH                        /* pressure, from the lowest 20 keys (lib/touch.h) */

enum { OBJ_SCENES, OBJ_SETTINGS, OBJ_PANEL, OBJ_NOBJ };          /* U01-U16, the settings, the panel's own */
#define APP_STORE_MAP {0xD0000u, 0xD2000u, 0xDC000u}

#define APP_BACKUP_OBJS {OBJ_SCENES, OBJ_SETTINGS}
#define APP_BACKUP_MAGIC 0x31524C50u     /* "PLR1" */
#define APP_BACKUP_VERSION 3u            /* scenes of 96 bytes; 2: 80 (0.3.0), 1: 64. The older ones restore, and are brought over */
#define APP_BACKUP_VERSION_MIN 1u
#define APP_BACKUP_WHAT "replaces all U scenes"
int app_backup_playing(void);
void app_backup_flush(void);
void app_backup_hold(int on);
void app_backup_restored(void);

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
void app_overload(void);
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);

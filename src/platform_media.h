#pragma once
#include "media_controls.h"

/* Платформенные бэкенды, кроме MPRIS: Windows (SMTC) и Android (MediaSession).
 * На остальных платформах это пустые заглушки, чтобы media_controls.c не
 * обрастал условной компиляцией. */
void platform_media_init(Player *player);
void platform_media_update(void);
void platform_media_shutdown(void);

Player *media_controls_player(void);

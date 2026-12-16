#pragma once
#include "media_controls.h"

/* Текущий Player для бэкендов (реализован в media_controls.c). */
Player *media_controls_player(void);

/* MPRIS 2 (org.mpris.MediaPlayer2) — стандарт Linux/BSD для медиа-клавиш,
 * панелей GNOME/KDE и апплетов. Регистрирует объекты org.mpris.MediaPlayer2.tunes
 * и .../Player на сессионной шине через GDBus; без шины молча отключается. */
void mpris_init(Player *player);
void mpris_update(void);
/* Позиция изменилась не по запросу панели (перемотка в плеере): шлём Seeked,
 * чтобы панели обновили индикатор. position_us — позиция в микросекундах. */
void mpris_position_changed(gint64 position_us);
void mpris_shutdown(void);

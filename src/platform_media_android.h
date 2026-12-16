/* ВНИМАНИЕ: задел для Android (MediaSession); к сборке пока не подключён. */
#pragma once

/* Android: Java-хелпер для MediaSession/уведомления с управлением
 * воспроизведением. Реализация — MediaControls.java, вызывается из
 * platform_media_android.c через JNI. На остальных платформах ничего не нужно. */
#ifdef __ANDROID__

#include <glib.h>

/* Показывает/обновляет уведомление с медиа-контролами. Пустые строки
 * допустимы; null_url — без обложки. state: 0=stopped, 1=paused, 2=playing. */
void tunes_android_media_update(const char *title, const char *artist, const char *album,
                                const char *cover_uri, gint64 duration_ms,
                                gint64 position_ms, int state);
void tunes_android_media_clear(void);

#endif

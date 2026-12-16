#include "media_controls.h"

/* Фасад над системными медиа-контролами. Сейчас подключён MPRIS 2 (mpris.c) —
 * стандарт Linux/BSD, который читают и GNOME, и KDE. Бэкенды Windows (SMTC,
 * platform_media_win32.c) и Android (MediaSession, platform_media_android.c)
 * написаны, но пока не собраны и не проверены на живой платформе, поэтому
 * здесь не вызываются: их подключение — отдельный шаг (место помечено ниже).
 * Так текущее изменение не рискует сломать сборки под Windows и Android. */
#if !defined(G_OS_WIN32) && !defined(__ANDROID__)
#include "mpris.h"
#define TUNES_MEDIA_MPRIS 1
#endif

static Player *g_player = NULL;

Player *media_controls_player(void) {
    return g_player;
}

/* Общая для всех бэкендов обработка команд системы: бэкенд лишь переводит
 * событие ОС (D-Bus-вызов, нажатие кнопки на карточке, нажатие в уведомлении)
 * в MediaCommand. Здесь — единая логика поверх Player, чтобы платформы не
 * расходились в поведении. */
void media_controls_dispatch(MediaCommand cmd, gint64 target) {
    Player *p = g_player;
    if (!p) return;

    switch (cmd) {
        case MEDIA_CMD_PLAY:
            /* Если уже играет — не перезапускаем с начала. */
            if (!player_is_playing(p) && player_get_current_track(p)) {
                player_toggle_pause(p);
            }
            break;
        case MEDIA_CMD_PAUSE:
            if (player_is_playing(p)) player_toggle_pause(p);
            break;
        case MEDIA_CMD_TOGGLE:
            player_toggle_pause(p);
            break;
        case MEDIA_CMD_NEXT:
            player_next(p);
            break;
        case MEDIA_CMD_PREV:
            player_prev(p);
            break;
        case MEDIA_CMD_STOP:
            /* «Стоп» (в т.ч. свайп уведомления на Android): ставим на паузу,
             * очередь сохраняем — потом можно продолжить с того же места. */
            if (player_is_playing(p)) player_toggle_pause(p);
            break;
        case MEDIA_CMD_SEEK:
            player_seek(p, target * 1000); /* микросекунды -> наносекунды */
            break;
        case MEDIA_CMD_SET_VOLUME:
            player_set_volume(p, CLAMP((double)target / 100.0, 0.0, 1.0));
            break;
    }
}

void media_controls_init(Player *player) {
    if (g_player) return;
    g_player = player;

#ifdef TUNES_MEDIA_MPRIS
    /* Без сессионной шины (ssh, чистая консоль) регистрация просто не удастся:
     * плеер продолжает работать без неё. */
    mpris_init(player);
#else
    /* Windows (SMTC) и Android (MediaSession): здесь будет вызов
     * platform_media_init(player), см. комментарий выше. */
#endif
}

void media_controls_update(void) {
    if (!g_player) return;
#ifdef TUNES_MEDIA_MPRIS
    mpris_update();
#endif
}

void media_controls_position_changed(gint64 position_ns) {
    if (!g_player) return;
#ifdef TUNES_MEDIA_MPRIS
    /* Перемотка ползунком в самом плеере: панели MPRIS обновляют индикатор по
     * сигналу Seeked. Иные платформы позицию отдельно не показывают. */
    mpris_position_changed(position_ns / 1000); /* ns -> µs */
#else
    (void)position_ns;
#endif
}

void media_controls_shutdown(void) {
    if (!g_player) return;
#ifdef TUNES_MEDIA_MPRIS
    mpris_shutdown();
#endif
    g_player = NULL;
}

#pragma once
#include "player.h"
#include <glib.h>

/* Системные элементы управления воспроизведением («медиа-клавиши» и карточка
 * «сейчас играет» на панели/в центре уведомлений).
 *
 * Поверхность у каждой ОС своя — MPRIS на Linux/BSD, SMTC на Windows,
 * MediaSession на Android, — но набор команд и данные один. Поэтому player.c
 * после каждого изменения состояния (смена трека, пауза, громкость, режимы)
 * вызывает media_controls_update(), а бэкенд сам решает, как это показать
 * системе. Обратно команды системы (play/pause, next/prev, seek, громкость)
 * приходят через media_controls_dispatch() и выполняются прямо над Player — так
 * поведение одинаково на всех платформах, а бэкенды остаются тонкими
 * адаптерами.
 *
 * Сейчас подключён бэкенд MPRIS (Linux/BSD, читается и GNOME, и KDE); задел под
 * Windows/Android (platform_media_*.[ch]) в сборку пока не добавлен — см.
 * src/media_controls.c. */

typedef enum {
    MEDIA_CMD_PLAY = 0,
    MEDIA_CMD_PAUSE,
    MEDIA_CMD_TOGGLE,
    MEDIA_CMD_NEXT,
    MEDIA_CMD_PREV,
    MEDIA_CMD_STOP,
    /* target — абсолютная позиция в микросекундах */
    MEDIA_CMD_SEEK,
    /* target — желаемая громкость 0..100 */
    MEDIA_CMD_SET_VOLUME,
} MediaCommand;

/* Запускает платформенный бэкенд. Вызывается один раз после создания Player.
 * Отсутствие системной шины/сервиса — не ошибка: бэкенд просто ничего не делает. */
void media_controls_init(Player *player);
/* Останавливает бэкенд и снимает регистрацию в системе. Вызывается при выходе
 * до освобождения Player. */
void media_controls_shutdown(void);
/* Сообщает бэкенду, что состояние плеера изменилось (трек, пауза, громкость,
 * режимы). */
void media_controls_update(void);
/* Сообщает системе, что позиция изменилась не по её запросу (перемотка
 * ползунком в самом плеере): MPRIS на это шлёт сигнал Seeked, панели по нему
 * синхронизируют индикатор. position_ns — абсолютная позиция в наносекундах. */
void media_controls_position_changed(gint64 position_ns);
/* Выполняет команду над текущим Player (общая часть всех бэкендов). */
void media_controls_dispatch(MediaCommand cmd, gint64 target);

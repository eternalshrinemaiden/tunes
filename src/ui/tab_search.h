#pragma once
#include "player.h"
#include <adwaita.h>

/* Раздел «Поиск» по медиатеке в духе Spotify: живой поиск с секциями
 * «Лучший результат», «Альбомы», «Исполнители», «Жанры» и виртуальным списком
 * треков. Страница живёт в общем content_stack окна рядом с остальными
 * разделами и владеет собственным стеком навигации — страницы альбома и
 * исполнителя открываются внутри него, не уводя пользователя из поиска. */

typedef struct _TabSearch TabSearch;

/* «Назад» из корня поиска: окно возвращает предыдущий раздел. */
typedef void (*TabSearchCloseFn)(gpointer user_data);
/* Клик по жанровому чипу: окно переключает вкладку «Жанры» с этим жанром. */
typedef void (*TabSearchOpenGenreFn)(const char *genre, gpointer user_data);

TabSearch *tab_search_new(Player *player, AdwOverlaySplitView *split_view);
GtkWidget  *tab_search_get_widget(TabSearch *sv);

/* Обновляет ссылку на медиатеку (пересобирает индекс поиска). */
void        tab_search_set_tracks(TabSearch *sv, GPtrArray *tracks);

/* Показывает корень поиска и ставит фокус в поле ввода. Если initial_query
 * задан — подставляет его и сразу выполняет поиск. */
void        tab_search_activate(TabSearch *sv, const char *initial_query);

/* Пересобирает результаты по текущему запросу (после смены tag-splitting:
 * группировка исполнителей и жанров зависит от настроек). */
void        tab_search_refresh(TabSearch *sv);

/* Подсвечивает играющий трек в списке результатов. */
void        tab_search_refresh_playing(TabSearch *sv, const char *playing_uri);

/* Открывает альбом/исполнителя в стеке поиска (вызывается окном из меню трека). */
void        tab_search_open_album(TabSearch *sv, const char *album, const char *album_artist);
void        tab_search_open_artist(TabSearch *sv, const char *artist);

void        tab_search_set_close_cb(TabSearch *sv, TabSearchCloseFn cb, gpointer user_data);
void        tab_search_set_open_genre_cb(TabSearch *sv, TabSearchOpenGenreFn cb,
                                          gpointer user_data);

void        tab_search_free(TabSearch *sv);

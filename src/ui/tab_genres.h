#pragma once
#include "player.h"
#include <adwaita.h>

typedef struct _TabGenres TabGenres;

TabGenres *tab_genres_new(Player *player, AdwOverlaySplitView *split_view);
GtkWidget  *tab_genres_get_widget(TabGenres *gv);
void        tab_genres_set_tracks(TabGenres *gv, GPtrArray *tracks);
/* Делает жанр активным фильтром (заменяя прежний выбор) и возвращает раздел на
 * корневую страницу. Используется ссылкой на жанр со страницы альбома. */
void        tab_genres_select_genre(TabGenres *gv, const char *genre);
/* Открывает альбом внутри стека раздела (страница жанра остаётся в истории). */
void        tab_genres_open_album(TabGenres *gv, const char *album, const char *album_artist);
/* Открывает страницу исполнителя внутри стека раздела жанров, не переключая
 * вкладку. */
void        tab_genres_open_artist(TabGenres *gv, const char *artist);
void        tab_genres_refresh_playing(TabGenres *gv, const char *playing_uri);
void        tab_genres_free(TabGenres *gv);

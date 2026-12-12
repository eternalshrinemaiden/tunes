#pragma once
#include "player.h"
#include <adwaita.h>

typedef struct _TabArtists TabArtists;

/* Какой набор исполнителей показывает раздел. */
typedef enum {
    TAB_ARTISTS_ALL,   /* все: artist и album_artist (вкладка «Все артисты») */
    TAB_ARTISTS_LIKED, /* только помеченные любимыми (вкладка «Любимые артисты») */
    TAB_ARTISTS_ALBUM, /* только «Исполнитель альбома» (вкладка «Артисты альбомов») */
} TabArtistsKind;

TabArtists *tab_artists_new(Player *player, AdwOverlaySplitView *split_view,
                              TabArtistsKind kind);
GtkWidget   *tab_artists_get_widget(TabArtists *arv);
void         tab_artists_set_tracks(TabArtists *arv, GPtrArray *tracks);
/* Открывает альбом внутри стека раздела (страница исполнителя остаётся в истории). */
void         tab_artists_open_album(TabArtists *arv, const char *album, const char *album_artist);
/* Открывает страницу исполнителя внутри стека раздела (пункт меню «Перейти к
 * исполнителю»). Ничего не делает, если такого исполнителя нет в медиатеке. */
void         tab_artists_open_artist(TabArtists *arv, const char *artist);
void         tab_artists_refresh_playing(TabArtists *arv, const char *playing_uri);
void         tab_artists_free(TabArtists *arv);

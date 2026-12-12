#pragma once
#include "player.h"
#include "view_discography.h"
#include <adwaita.h>

typedef struct _TabReleases TabReleases;

/* Вкладка со списком релизов всей медиатеки (альбомы и синглы), отсортированных
 * по sort_mode. Отрисовка — как на странице дискографии исполнителя. */
TabReleases *tab_releases_new(Player *player, AdwOverlaySplitView *split_view,
                                const char *title, ViewDiscographySortMode sort_mode);
GtkWidget    *tab_releases_get_widget(TabReleases *rv);
void          tab_releases_set_tracks(TabReleases *rv, GPtrArray *tracks);
void          tab_releases_refresh_playing(TabReleases *rv, const char *playing_uri);
/* Открывает альбом/исполнителя в стеке этой вкладки, не переключая раздел. */
void          tab_releases_open_album(TabReleases *rv, const char *album,
                                       const char *album_artist);
void          tab_releases_open_artist(TabReleases *rv, const char *artist);
void          tab_releases_free(TabReleases *rv);

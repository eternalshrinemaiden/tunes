#pragma once
#include "player.h"
#include <adwaita.h>

typedef struct _TabTracks TabTracks;

/* singles_only: TRUE — раздел показывает только синглы (треки без альбома),
 * остальное поведение как у вкладки «Все треки». */
TabTracks *tab_tracks_new(Player *player, AdwOverlaySplitView *split_view,
                            gboolean singles_only);
GtkWidget  *tab_tracks_get_widget(TabTracks *tv);
void        tab_tracks_set_tracks(TabTracks *tv, GPtrArray *tracks);
/* Открывает альбом внутри стека раздела «Треки». */
void        tab_tracks_open_album(TabTracks *tv, const char *album, const char *album_artist);
/* Открывает страницу исполнителя внутри стека раздела «Треки», не переключая
 * вкладку. */
void        tab_tracks_open_artist(TabTracks *tv, const char *artist);
void        tab_tracks_refresh_playing(TabTracks *tv, const char *playing_uri);
void        tab_tracks_free(TabTracks *tv);

#pragma once
#include "player.h"
#include "menu_viewcontrols.h"
#include <adwaita.h>

typedef struct _TabAlbums TabAlbums;

TabAlbums *tab_albums_new(Player *player, AdwOverlaySplitView *split_view,
                            gboolean liked_only);
GtkWidget  *tab_albums_get_widget(TabAlbums *av);
MenuViewcontrols *tab_albums_get_controls(TabAlbums *av);
void        tab_albums_set_tracks(TabAlbums *av, GPtrArray *tracks);
void        tab_albums_refresh_playing(TabAlbums *av, const char *playing_uri);
/* Открывает страницу альбома (используется пунктом меню «Открыть альбом»). */
void        tab_albums_open_album(TabAlbums *av, const char *album, const char *album_artist);
/* Открывает страницу исполнителя внутри стека раздела альбомов, не переключая
 * вкладку. */
void        tab_albums_open_artist(TabAlbums *av, const char *artist);
void        tab_albums_free(TabAlbums *av);

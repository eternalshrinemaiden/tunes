#pragma once
#include "player.h"
#include "playlist.h"
#include <adwaita.h>

typedef struct _TabPlaylist TabPlaylist;

/* Создаёт раздел плейлистов: добавляет свои строки в боковую панель и страницу
 * в стек контента (имя страницы — "playlists"). */
TabPlaylist *tab_playlist_new(Player *player,
                                  AdwOverlaySplitView *split_view,
                                  GtkListBox *sidebar_list,
                                  GtkStack *content_stack);

/* Обновляет ссылку на медиатеку (для сопоставления записей плейлистов). */
void tab_playlist_set_tracks(TabPlaylist *pv, GPtrArray *tracks);

/* Открывает плейлист в области контента. */
void tab_playlist_show(TabPlaylist *pv, const char *path);

/* Пересканирует плейлисты (например, после создания нового). Если select_path
 * задан — выделяет соответствующий пункт в боковой панели. */
void tab_playlist_reload(TabPlaylist *pv, const char *select_path);

gboolean    tab_playlist_is_favorite(TabPlaylist *pv, const char *uri);
void        tab_playlist_set_favorite(TabPlaylist *pv, const char *uri, gboolean favorite);
GPtrArray  *tab_playlist_get_playlists(TabPlaylist *pv); /* заимствованный массив */
/* Есть ли трек в плейлисте по пути (FALSE, если плейлист не найден). */
gboolean    tab_playlist_contains_uri(TabPlaylist *pv, const char *path, const char *uri);
void        tab_playlist_add_uri(TabPlaylist *pv, const char *path, const char *uri);
/* Добавляет трек, даже если он уже есть (вторая копия). */
void        tab_playlist_add_uri_dup(TabPlaylist *pv, const char *path, const char *uri);
/* Удаляет трек вместе со всеми его копиями. */
void        tab_playlist_remove_uri(TabPlaylist *pv, const char *path, const char *uri);

/* Обновляет подсветку играющего трека в списке текущего плейлиста. */
void        tab_playlist_refresh_playing(TabPlaylist *pv, const char *playing_uri);

/* Открывает альбом внутри стека раздела плейлистов. */
void        tab_playlist_open_album(TabPlaylist *pv, const char *album, const char *album_artist);

/* Открывает страницу исполнителя внутри стека раздела плейлистов, не переключая
 * вкладку. */
void        tab_playlist_open_artist(TabPlaylist *pv, const char *artist);

/* Диалог создания нового плейлиста. */
void tab_playlist_create_dialog(TabPlaylist *pv, GtkWidget *parent);

/* Диалог переименования плейлиста по его пути (parent — окно/виджет для
 * показа). Для «Любимых треков» не показывается. */
void tab_playlist_rename_dialog(TabPlaylist *pv, const char *path, GtkWidget *parent);

/* Диалог подтверждения удаления плейлиста. Для «Любимых треков» не
 * показывается. */
void tab_playlist_delete_dialog(TabPlaylist *pv, const char *path, GtkWidget *parent);

void tab_playlist_free(TabPlaylist *pv);

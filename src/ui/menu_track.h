#pragma once
#include "player.h"
#include "playlist.h"
#include "track.h"
#include <adwaita.h>

/* Контекст, в котором трек показан пользователю. От него зависит состав меню:
 * например, на странице самого альбома пункт «Открыть альбом» не нужен.
 * Объекты медиатеки разделяются между списками (один и тот же Track виден и во
 * вкладке «Треки», и на странице альбома), поэтому контекст хранится не в самом
 * Track, а в строке-представлении трека и передаётся из неё в меню. */
typedef enum {
    MENU_TRACK_CONTEXT_TRACKS,     /* вкладка «Треки» */
    MENU_TRACK_CONTEXT_ALBUM,      /* страница альбома */
    MENU_TRACK_CONTEXT_ARTIST,     /* треки исполнителя */
    MENU_TRACK_CONTEXT_GENRE,      /* треки жанра */
    MENU_TRACK_CONTEXT_QUEUE,      /* панель очереди */
    MENU_TRACK_CONTEXT_PLAYER_BAR, /* плеер-бар */
} MenuTrackContext;

/* Обработчик пункта «Открыть альбом». Регистрируется окном. */
typedef void (*MenuTrackOpenAlbumFn)(const char *album, const char *album_artist,
                                 gpointer user_data);
void menu_track_set_open_album_cb(MenuTrackOpenAlbumFn cb, gpointer user_data);

/* Обработчик пункта «Перейти к исполнителю». Регистрируется окном: раздел с
 * страницами исполнителей — «Исполнители», поэтому окно переключает вкладку. */
typedef void (*MenuTrackOpenArtistFn)(const char *artist, gpointer user_data);
void menu_track_set_open_artist_cb(MenuTrackOpenArtistFn cb, gpointer user_data);

/* Обработчик пункта «Сведения». Регистрируется окном: оно открывает диалог
 * сведений о треке (с возможностью перехода в режим редактирования тегов). */
typedef void (*MenuTrackShowInfoFn)(Track *track, gpointer user_data);
void menu_track_set_show_info_cb(MenuTrackShowInfoFn cb, gpointer user_data);

/* Плейлисты. Колбэки регистрируются окном (у него есть доступ к разделу). */
typedef gboolean   (*MenuTrackIsFavoriteFn)(const char *uri, gpointer user_data);
typedef void       (*MenuTrackToggleFavoriteFn)(const char *uri, gboolean favorite,
                                            gpointer user_data);
/* Заимствованный массив Playlist*, живущий до пересканирования. */
typedef GPtrArray *(*MenuTrackListPlaylistsFn)(gpointer user_data);
/* Есть ли трек в плейлисте по пути — для галочек в подменю плейлистов. */
typedef gboolean   (*MenuTrackPlaylistHasFn)(const char *playlist_path, const char *uri,
                                         gpointer user_data);
/* Нажатие пункта плейлиста. Если трек уже в плейлисте, обработчик сам решает,
 * что делать (например, спросить пользователя). */
typedef void       (*MenuTrackTogglePlaylistFn)(const char *playlist_path, const char *uri,
                                            gpointer user_data);

void menu_track_set_playlist_cbs(MenuTrackIsFavoriteFn is_favorite,
                                 MenuTrackToggleFavoriteFn toggle_favorite,
                                 MenuTrackListPlaylistsFn list_playlists,
                                 MenuTrackPlaylistHasFn playlist_has,
                                 MenuTrackTogglePlaylistFn toggle_playlist,
                                 gpointer user_data);

/* Строит всплывающее меню трека с учётом контекста. */
GtkWidget *menu_track_popover_new(Track *track, MenuTrackContext context, Player *player);

/* Стилизованная кнопка «три точки» без привязанного меню. */
GtkWidget *menu_track_button_new(void);

/* Открывает menu_button по правому клику и долгому нажатию основной кнопкой. */
void menu_track_add_triggers(GtkWidget *target, GtkWidget *menu_button);

/* Навешивает меню на строку трека (AdwActionRow): кнопка «…» и сердечко
 * добавляются суффиксами, а строка запоминает свой контекст. */
void menu_track_attach(GtkWidget *row, Track *track, MenuTrackContext context, Player *player);

/* Вариант для виртуализированных списков (GtkListView), где строки — обычные
 * виджеты, а не AdwActionRow (в GtkListView он недопустим), и переиспользуются:
 * меню и сердечко навешиваются один раз при создании строки в контейнер
 * suffix_box, а текущий трек подставляется при каждой привязке через
 * menu_track_row_set_track(). Так на строку не накапливаются новые кнопки. */
GtkWidget *menu_track_attach_row(GtkWidget *row, GtkWidget *suffix_box,
                                 MenuTrackContext context, Player *player);

/* Меняет трек, к которому привязаны меню и сердечко строки (NULL — очистить). */
void menu_track_row_set_track(GtkWidget *row, Track *track);

/* Кнопка-«сердечко» для добавления трека в любимые (пустой uri — неактивна). */
GtkWidget *track_favorite_button_new(const char *uri);
/* Меняет трек, к которому привязана кнопка, и обновляет её вид. */
void       track_favorite_button_set_uri(GtkWidget *button, const char *uri);

/* «Сердечко» для пометки любимого альбома/исполнителя (как в Spotify: отметка
 * сущности, а не добавление треков в «Любимые треки»). Состояние хранит модуль
 * favorites, пометка переживает пересканирование. */
GtkWidget *favorite_album_button_new(const char *album, const char *album_artist);
GtkWidget *favorite_artist_button_new(const char *artist);

/* Контекстные меню карточек альбома/исполнителя в разделах медиатеки. tracks —
 * заимствованный массив треков сущности (живёт у вызывающего, используется
 * пунктами «Воспроизвести»/«Добавить в очередь»). Меню строится заново при
 * каждом открытии: состояние «любимых» могло измениться. */
GtkWidget *album_menu_popover_new(Player *player, GPtrArray *tracks,
                                  const char *album, const char *album_artist);
GtkWidget *artist_menu_popover_new(Player *player, GPtrArray *tracks,
                                   const char *artist);

/* Обновляет все созданные кнопки-«сердечки» (треки, альбомы, исполнители) по
 * текущему состоянию. */
void       menu_track_refresh_favorites(void);

/* После закрытия popover отвязывает его от кнопки, чтобы при следующем открытии
 * меню строилось заново: состояние «любимых» и список плейлистов могли
 * измениться. Используется вместе с gtk_menu_button_set_create_popup_func(). */
void menu_track_detach_on_close(GtkWidget *popover, GtkWidget *button);

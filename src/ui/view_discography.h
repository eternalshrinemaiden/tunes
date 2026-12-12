#pragma once
#include "player.h"
#include <adwaita.h>

/* Список релизов (альбомов и синглов) в том же виде, что и на странице
 * дискографии исполнителя: карточка альбома со своими треками и отдельные
 * строки синглов, фильтр по типам релизов и переключатель сортировки по дате.
 * Используется и внутри страницы исполнителя, и во вкладках «Недавно
 * добавленные» / «Новые релизы». */

/* По какому полю сортировать релизы. */
typedef enum {
    DISCOGRAPHY_SORT_RELEASE = 0, /* по дате выхода (тег date) */
    DISCOGRAPHY_SORT_ADDED,       /* по дате добавления в медиатеку (added) */
} ViewDiscographySortMode;

/* Описание альбома для списка релизов. */
typedef struct {
    char *album;
    char *album_artist;
    char *cover;
    char *date;   /* ISO-дата релиза (может быть NULL) */
    guint year;
    guint track_count;
    guint total_duration;
    gint64 added; /* самая свежая дата добавления среди треков альбома */
    gboolean is_ep;
    GPtrArray *tracks; /* заимствованные Track* этого альбома */
} ViewDiscographyAlbumEntry;

/* Освобождает ViewDiscographyAlbumEntry* (в т.ч. как free-func для GPtrArray). */
void view_discography_album_entry_free(gpointer data);

/* Собирает альбомы (без синглов) из tracks. artist == NULL — все альбомы
 * медиатеки; иначе только те, где artist указан исполнителем альбома (с учётом
 * разбиения тегов). Возвращает GPtrArray<ViewDiscographyAlbumEntry*> (владеет элементами). */
GPtrArray *view_discography_collect_albums(GPtrArray *tracks, const char *artist);

/* Сравнение альбомов по дате релиза для полок. user_data — GINT_TO_POINTER(desc). */
gint view_discography_compare_album_date(gconstpointer a, gconstpointer b, gpointer user_data);

/* Строка альбома для компактных полок (обложка, название, дата, исполнитель и
 * суммарная длительность). Активируется через view_discography_album_row_activated. */
GtkWidget *view_discography_album_entry_row(const ViewDiscographyAlbumEntry *e);

/* Обработчик row-activated для полок со строками view_discography_album_entry_row:
 * открывает альбом через данные строки "open-fn"/"open-data". */
void view_discography_album_row_activated(GtkListBox *box, GtkListBoxRow *row, gpointer user_data);

/* Открытие альбома из списка (клик по строке-заголовку альбома). */
typedef void (*ViewDiscographyOpenAlbumFn)(const char *album, const char *album_artist,
                                       gpointer user_data);

typedef struct _ViewDiscography ViewDiscography;

/* Создаёт список релизов. sort_mode задаёт поле сортировки (направление
 * переключается кнопкой «Сначала новые/старые»), on_open_album может быть NULL. */
ViewDiscography *view_discography_new(Player *player, ViewDiscographySortMode sort_mode,
                                      ViewDiscographyOpenAlbumFn on_open_album,
                                      gpointer user_data);

/* Прокручиваемое содержимое (список + пустое состояние) для упаковки в
 * страницу. Владеется ViewDiscography. */
GtkWidget *view_discography_get_widget(ViewDiscography *dv);

/* Виджет управления списком (выпадающий список типа релиза + переключатель
 * сортировки) для размещения в шапке страницы. Владеется ViewDiscography. */
GtkWidget *view_discography_get_controls(ViewDiscography *dv);

/* Задаёт релизы. dv удерживает ссылки на albums (GPtrArray<ViewDiscographyAlbumEntry*>) и
 * singles (GPtrArray<Track*>); вызывающий сохраняет владение своими ссылками.
 * artist — имя исполнителя дискографии; NULL — медиатека в целом (у синглов в
 * подписи тогда показывается исполнитель трека). */
void view_discography_set_entries(ViewDiscography *dv, GPtrArray *albums,
                                  GPtrArray *singles, const char *artist);

/* Обновляет подсветку играющего трека (свойство "playing" элементов списка). */
void view_discography_refresh_playing(ViewDiscography *dv, const char *playing_uri);

/* Общее число релизов (альбомы + синглы) без учёта фильтра — для счётчика. */
guint view_discography_get_total(ViewDiscography *dv);

void view_discography_free(ViewDiscography *dv);

#pragma once
#include "menu_viewcontrols.h"
#include <adwaita.h>

typedef struct _MediaBrowser MediaBrowser;

/* Коллбэки для извлечения данных из произвольного GObject-элемента модели */
typedef const char *(*MediaItemTextFn)(GObject *item);
typedef const char *(*MediaItemDateFn)(GObject *item);
typedef void        (*MediaItemActivatedFn)(GObject *item, gpointer user_data);
/* Строит контекстное меню (popover) для элемента карточки. user_data — тот же,
 * что передан в media_browser_new. Меню пересоздаётся при каждом открытии:
 * состояние «любимых» могло измениться. */
typedef GtkWidget  *(*MediaItemMenuFn)(GObject *item, gpointer user_data);

typedef struct {
    const char *title_col_name;
    const char *subtitle_col_name;
    const char *date_col_name;      /* NULL, если колонка года не нужна */

    MediaItemTextFn get_title;
    MediaItemTextFn get_subtitle;   /* Может быть NULL (например, для жанров) */
    MediaItemTextFn get_cover_path;
    MediaItemDateFn get_date;       /* ISO-дата релиза; может быть NULL */

    /* Контекстное меню карточки (правый клик / долгое нажатие).
     * NULL — карточки без контекстного меню. */
    MediaItemMenuFn make_menu;

    /* Обрезать обложки по кругу (исполнители). */
    gboolean round_covers;

    /* Пустое состояние (список пуст): иконка/заголовок/описание AdwStatusPage.
     * icon_title обязательны, description может быть NULL. */
    const char *empty_icon;
    const char *empty_title;
    const char *empty_description;
} MediaBrowserConfig;

MediaBrowser *media_browser_new(GListStore *store,
                                MenuViewcontrols *controls,
                                const MediaBrowserConfig *config,
                                MediaItemActivatedFn on_activate,
                                gpointer user_data);

GtkWidget    *media_browser_get_widget(MediaBrowser *mb);
void          media_browser_refresh(MediaBrowser *mb);
void          media_browser_free(MediaBrowser *mb);

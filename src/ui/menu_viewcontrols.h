#pragma once
#include <adwaita.h>

typedef enum {
    MENU_VIEWCONTROLS_MODE_GRID,
    MENU_VIEWCONTROLS_MODE_LIST
} MenuViewcontrolsMode;

typedef enum {
    MENU_VIEWCONTROLS_ZOOM_SMALL  = 0,
    MENU_VIEWCONTROLS_ZOOM_MEDIUM = 1,
    MENU_VIEWCONTROLS_ZOOM_LARGE  = 2
} MenuViewcontrolsZoom;

typedef enum {
    MENU_VIEWCONTROLS_SORT_TITLE  = 0,
    MENU_VIEWCONTROLS_SORT_ARTIST = 1,
    MENU_VIEWCONTROLS_SORT_YEAR   = 2
} MenuViewcontrolsSortField;

typedef struct _MenuViewcontrols MenuViewcontrols;

typedef void (*MenuViewcontrolsChangedCb)(MenuViewcontrols *vc, gpointer user_data);

MenuViewcontrols *menu_viewcontrols_new(gboolean show_year_sort,
                                        MenuViewcontrolsChangedCb on_changed,
                                        gpointer user_data);
GtkWidget    *menu_viewcontrols_get_widget(MenuViewcontrols *vc);

MenuViewcontrolsMode      menu_viewcontrols_get_mode(MenuViewcontrols *vc);
MenuViewcontrolsZoom      menu_viewcontrols_get_zoom(MenuViewcontrols *vc);
MenuViewcontrolsSortField menu_viewcontrols_get_sort_field(MenuViewcontrols *vc);
gboolean      menu_viewcontrols_get_sort_descending(MenuViewcontrols *vc);

/* Программно задать сортировку (например, после клика по столбцу таблицы). */
void          menu_viewcontrols_set_sort(MenuViewcontrols *vc, MenuViewcontrolsSortField field, gboolean descending);

/* Программно задать режим отображения и размер элементов. */
void          menu_viewcontrols_set_mode(MenuViewcontrols *vc, MenuViewcontrolsMode mode);
void          menu_viewcontrols_set_zoom(MenuViewcontrols *vc, MenuViewcontrolsZoom zoom);

/* Вспомогательные геттеры размеров в пикселях в зависимости от зума */
int           menu_viewcontrols_get_grid_cover_size(MenuViewcontrols *vc);
int           menu_viewcontrols_get_list_cover_size(MenuViewcontrols *vc);

void          menu_viewcontrols_free(MenuViewcontrols *vc);

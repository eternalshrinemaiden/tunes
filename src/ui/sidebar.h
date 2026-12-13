#pragma once
#include <adwaita.h>

typedef struct _Sidebar Sidebar;

/* Действия, о которых сайдбар сообщает окну: сам он не знает ни о содержимом
 * разделов, ни о состоянии плеера. */
typedef struct {
    void (*on_search)(gpointer user_data);
    void (*on_create_playlist)(gpointer user_data);
    /* page_id может быть NULL у декоративных строк (заголовков). */
    void (*on_row_selected)(const char *page_id, GtkListBoxRow *row,
                            gpointer user_data);
} SidebarCallbacks;

/* Создаёт боковую панель «Музыка»: шапку (поиск, заголовок, главное меню,
 * спиннер сканирования), список разделов и страницу навигации, которую окно
 * кладёт в AdwOverlaySplitView. */
Sidebar   *sidebar_new(const SidebarCallbacks *callbacks, gpointer user_data);
GtkWidget *sidebar_get_widget(Sidebar *sidebar); /* AdwNavigationPage */
GtkListBox *sidebar_get_list(Sidebar *sidebar);

/* Индикатор сканирования в шапке: виден и крутится только во время скана. */
void       sidebar_set_scanning(Sidebar *sidebar, gboolean scanning);

/* Программный выбор раздела по page-id: подсветка и содержимое синхронизируются
 * через событие row-selected. */
void       sidebar_select_page(Sidebar *sidebar, const char *page_id);
void       sidebar_unselect(Sidebar *sidebar);
GtkListBoxRow *sidebar_get_selected_row(Sidebar *sidebar);

/* Строка плейлиста по пути: по page-id «playlists» нельзя отличить конкретный
 * плейлист, а после поиска нужно вернуть именно прежний. */
GtkListBoxRow *sidebar_find_playlist_row(Sidebar *sidebar, const char *path);

void       sidebar_free(Sidebar *sidebar);

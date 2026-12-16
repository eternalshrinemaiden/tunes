#include "sidebar.h"
#include "ui_helpers.h"

#include <glib/gi18n.h>

struct _Sidebar {
    SidebarCallbacks callbacks;
    gpointer user_data;

    AdwNavigationPage *page; /* корень боковой панели */
    GtkListBox *list;
    GtkSpinner *spinner;
};

/* ===================== шапка боковой панели ===================== */

static GtkWidget *create_primary_menu_button(void) {
    GMenu *menu = g_menu_new();

    GMenu *section_lib = g_menu_new();
    g_menu_append(section_lib, _("Поиск"), "win.search");
    g_menu_append(section_lib, _("Обновить медиатеку"), "win.refresh");
    g_menu_append_section(menu, NULL, G_MENU_MODEL(section_lib));

    GMenu *section_app = g_menu_new();
    g_menu_append(section_app, _("Настройки"), "win.settings");
    g_menu_append(section_app, _("Комбинации клавиш"), "win.shortcuts");
    g_menu_append(section_app, _("О приложении"), "win.about");
    g_menu_append_section(menu, NULL, G_MENU_MODEL(section_app));

    GtkWidget *menu_btn = gtk_menu_button_new();
    gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(menu_btn), "open-menu-symbolic");
    gtk_widget_set_tooltip_text(menu_btn, _("Главное меню"));
    gtk_menu_button_set_menu_model(GTK_MENU_BUTTON(menu_btn), G_MENU_MODEL(menu));
    gtk_menu_button_set_primary(GTK_MENU_BUTTON(menu_btn), TRUE);

    g_object_unref(section_lib);
    g_object_unref(section_app);
    g_object_unref(menu);

    return menu_btn;
}

static void on_search_button_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn;
    Sidebar *sidebar = user_data;
    if (sidebar->callbacks.on_search)
        sidebar->callbacks.on_search(sidebar->user_data);
}

static void on_create_playlist_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn;
    Sidebar *sidebar = user_data;
    if (sidebar->callbacks.on_create_playlist)
        sidebar->callbacks.on_create_playlist(sidebar->user_data);
}

static void on_row_selected(GtkListBox *box, GtkListBoxRow *row, gpointer user_data) {
    (void)box;
    if (!row) return;

    Sidebar *sidebar = user_data;
    if (!sidebar->callbacks.on_row_selected) return;

    const char *page_id = g_object_get_data(G_OBJECT(row), "page-id");
    sidebar->callbacks.on_row_selected(page_id, row, sidebar->user_data);
}

/* ===================== список разделов ===================== */

static void append_header(Sidebar *sidebar, const char *title, GtkWidget *suffix) {
    gtk_list_box_append(sidebar->list,
                        ui_create_sidebar_section_header(title, suffix));
}

static void append_row(Sidebar *sidebar, const char *page_id, const char *title,
                       const char *icon_name) {
    gtk_list_box_append(sidebar->list,
                        ui_create_sidebar_row(page_id, title, icon_name));
}

Sidebar *sidebar_new(const SidebarCallbacks *callbacks, gpointer user_data) {
    Sidebar *sidebar = g_new0(Sidebar, 1);
    if (callbacks) sidebar->callbacks = *callbacks;
    sidebar->user_data = user_data;

    AdwToolbarView *tv = ADW_TOOLBAR_VIEW(adw_toolbar_view_new());
    AdwHeaderBar *hb = ADW_HEADER_BAR(adw_header_bar_new());
    adw_header_bar_set_show_end_title_buttons(hb, FALSE);
    adw_header_bar_set_title_widget(hb, GTK_WIDGET(adw_window_title_new(_("Музыка"), NULL)));

    /* Кнопка поиска — слева от заголовка «Музыка». */
    GtkWidget *search_btn = gtk_button_new_from_icon_name("system-search-symbolic");
    gtk_widget_add_css_class(search_btn, "flat");
    gtk_widget_set_tooltip_text(search_btn, _("Поиск (Ctrl+F)"));
    g_signal_connect(search_btn, "clicked", G_CALLBACK(on_search_button_clicked), sidebar);
    adw_header_bar_pack_start(hb, search_btn);

    adw_header_bar_pack_end(hb, create_primary_menu_button());

    GtkWidget *spinner = gtk_spinner_new();
    sidebar->spinner = GTK_SPINNER(spinner);
    adw_header_bar_pack_end(hb, spinner);

    adw_toolbar_view_add_top_bar(tv, GTK_WIDGET(hb));

    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    sidebar->list = GTK_LIST_BOX(gtk_list_box_new());
    gtk_widget_add_css_class(GTK_WIDGET(sidebar->list), "navigation-sidebar");

    /* «Обзор»: подборки релизов всей медиатеки. */
    append_header(sidebar, _("Обзор"), NULL);
    append_row(sidebar, "recently-added", _("Недавно добавленные"),
               "document-open-recent-symbolic");
    append_row(sidebar, "new-releases", _("Новые релизы"), "fire-symbolic");

    /* «Медиатека»: полные списки треков, релизов, исполнителей и жанров. */
    append_header(sidebar, _("Медиатека"), NULL);
    append_row(sidebar, "tracks", _("Треки"), "folder-music-symbolic");
    append_row(sidebar, "albums", _("Альбомы"), "cd-symbolic");
    append_row(sidebar, "singles", _("Синглы"), "cd-single-symbolic");
    append_row(sidebar, "artists", _("Исполнители"), "people-symbolic");
    append_row(sidebar, "album-artists", _("Исполнители альбомов"),
               "people-cd-symbolic");
    append_row(sidebar, "genres", _("Жанры"), "symbols-symbolic");

    /* «Любимое»: избранные треки, альбомы и исполнители. Строку «Треки»
     * добавляет раздел плейлистов — «Любимые треки» это плейлист на диске,
     * который появляется только после фонового сканирования. */
    GtkWidget *favorites_header = ui_create_sidebar_section_header(_("Любимое"), NULL);
    g_object_set_data(G_OBJECT(favorites_header), "sidebar-role", "favorites-header");
    gtk_list_box_append(sidebar->list, favorites_header);
    append_row(sidebar, "favorite-albums", _("Альбомы"), "cd-heart-symbolic");
    append_row(sidebar, "favorite-artists", _("Исполнители"),
               "people-heart-symbolic");

    /* «Плейлисты» с кнопкой создания справа. Роль строки-подзаголовка отмечена
     * в данных, чтобы раздел плейлистов знал, куда добавлять строки. */
    GtkWidget *create_btn = gtk_button_new_from_icon_name("list-add-symbolic");
    gtk_widget_add_css_class(create_btn, "flat");
    gtk_widget_set_valign(create_btn, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(create_btn, _("Создать плейлист"));
    g_signal_connect(create_btn, "clicked", G_CALLBACK(on_create_playlist_clicked), sidebar);
    GtkWidget *playlists_header = ui_create_sidebar_section_header(_("Плейлисты"), create_btn);
    g_object_set_data(G_OBJECT(playlists_header), "sidebar-role", "playlists-header");
    gtk_list_box_append(sidebar->list, playlists_header);

    g_signal_connect(sidebar->list, "row-selected", G_CALLBACK(on_row_selected), sidebar);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll),
                                  GTK_WIDGET(sidebar->list));
    /* Резерв под нижним плеер-баром: список разделов — страничный скролл. */
    ui_add_bottom_inset(GTK_WIDGET(sidebar->list));
    gtk_widget_set_vexpand(scroll, TRUE);
    adw_toolbar_view_set_content(tv, scroll);

    sidebar->page = adw_navigation_page_new(GTK_WIDGET(tv), _("Музыка"));
    return sidebar;
}

GtkWidget *sidebar_get_widget(Sidebar *sidebar) {
    return GTK_WIDGET(sidebar->page);
}

GtkListBox *sidebar_get_list(Sidebar *sidebar) {
    return sidebar->list;
}

void sidebar_set_scanning(Sidebar *sidebar, gboolean scanning) {
    gtk_widget_set_visible(GTK_WIDGET(sidebar->spinner), scanning);
    gtk_spinner_set_spinning(sidebar->spinner, scanning);
}

void sidebar_select_page(Sidebar *sidebar, const char *page_id) {
    for (GtkWidget *row = gtk_widget_get_first_child(GTK_WIDGET(sidebar->list));
         row != NULL; row = gtk_widget_get_next_sibling(row)) {
        if (!GTK_IS_LIST_BOX_ROW(row)) continue;
        if (g_strcmp0(g_object_get_data(G_OBJECT(row), "page-id"), page_id) == 0) {
            gtk_list_box_select_row(sidebar->list, GTK_LIST_BOX_ROW(row));
            return;
        }
    }
}

void sidebar_unselect(Sidebar *sidebar) {
    gtk_list_box_unselect_all(sidebar->list);
}

GtkListBoxRow *sidebar_get_selected_row(Sidebar *sidebar) {
    return gtk_list_box_get_selected_row(sidebar->list);
}

GtkListBoxRow *sidebar_find_playlist_row(Sidebar *sidebar, const char *path) {
    for (GtkWidget *row = gtk_widget_get_first_child(GTK_WIDGET(sidebar->list));
         row != NULL; row = gtk_widget_get_next_sibling(row)) {
        if (!GTK_IS_LIST_BOX_ROW(row)) continue;
        const char *row_path = g_object_get_data(G_OBJECT(row), "playlist-path");
        if (g_strcmp0(row_path, path) == 0)
            return GTK_LIST_BOX_ROW(row);
    }
    return NULL;
}

void sidebar_free(Sidebar *sidebar) {
    if (!sidebar) return;
    g_free(sidebar);
}

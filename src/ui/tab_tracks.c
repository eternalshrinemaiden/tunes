#include "tab_tracks.h"
#include "view_album_details.h"
#include "view_artist_details.h"
#include "view_tracklist.h"
#include "ui_helpers.h"
#include "menu_viewcontrols.h"
#include <glib/gi18n.h>

struct _TabTracks {
    Player *player;
    GPtrArray *tracks;   /* полная медиатека: нужна для страниц альбома/исполнителя */
    GPtrArray *display;  /* что показывает список (в режиме «Синглы» — подмножество) */
    gboolean singles_only;
    AdwNavigationView *nav;
    AdwNavigationPage *root;
    ViewTracklist *list;
    MenuViewcontrols *controls;
    GtkWidget *list_stack; /* список либо пустое состояние (AdwStatusPage) */
    GtkWidget *title_widget; /* титул шапки со счётчиком */
    GtkWidget *play_btn;
    GtkWidget *shuffle_btn;
    /* Намерение перемешивания: сам переключатель текущее воспроизведение не
     * трогает (в т.ч. индикатор на экране «сейчас играет»), оно применяется
     * только в момент запуска — кнопкой «Воспроизвести» или кликом по треку. */
    gboolean shuffle_pending;
};

static void on_controls_changed(MenuViewcontrols *vc, gpointer user_data) {
    (void)vc;
    TabTracks *tv = user_data;
    view_tracklist_refresh(tv->list);
}

static void on_play_all_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn;
    TabTracks *tv = user_data;
    guint n = view_tracklist_get_visible_count(tv->list);
    if (n == 0) return;

    if (tv->shuffle_pending) player_set_shuffle(tv->player, TRUE);
    guint start = tv->shuffle_pending ? (guint)g_random_int_range(0, (gint)n) : 0;
    view_tracklist_play_position(tv->list, start);
}

static void on_shuffle_toggled(GtkToggleButton *btn, gpointer user_data) {
    TabTracks *tv = user_data;
    tv->shuffle_pending = gtk_toggle_button_get_active(btn);
}

static void on_track_activated(ViewTracklist *tl, guint position, gpointer user_data) {
    TabTracks *tv = user_data;
    if (tv->shuffle_pending) player_set_shuffle(tv->player, TRUE);
    view_tracklist_play_position(tl, position);
}

TabTracks *tab_tracks_new(Player *player, AdwOverlaySplitView *split_view,
                            gboolean singles_only) {
    TabTracks *tv = g_new0(TabTracks, 1);
    tv->player = player;
    tv->singles_only = singles_only;
    tv->controls = menu_viewcontrols_new(TRUE, on_controls_changed, tv);
    ViewTracklistConfig cfg = {
        .context = MENU_TRACK_CONTEXT_TRACKS,
        .controls = tv->controls,
        .bottom_inset = TRUE, /* список — страница: резерв под плеер-баром */
        .on_activate = on_track_activated,
        .user_data = tv,
    };
    tv->list = view_tracklist_new(player, &cfg);

    GtkWidget *hb = ui_create_content_header(split_view);
    tv->title_widget = ui_content_header_title(hb, singles_only ? _("Синглы") : _("Треки"));
    GtkWidget *play_group = ui_create_play_shuffle_group(&tv->play_btn, &tv->shuffle_btn);
    g_signal_connect(tv->play_btn, "clicked", G_CALLBACK(on_play_all_clicked), tv);
    g_signal_connect(tv->shuffle_btn, "toggled", G_CALLBACK(on_shuffle_toggled), tv);
    adw_header_bar_pack_start(ADW_HEADER_BAR(hb), play_group);
    adw_header_bar_pack_end(ADW_HEADER_BAR(hb), menu_viewcontrols_get_widget(tv->controls));

    AdwToolbarView *toolbar_view = ADW_TOOLBAR_VIEW(adw_toolbar_view_new());
    gtk_widget_add_css_class(GTK_WIDGET(toolbar_view), "view");
    adw_toolbar_view_set_top_bar_style(toolbar_view, ADW_TOOLBAR_FLAT);
    adw_toolbar_view_add_top_bar(toolbar_view, hb);

    /* Список треков и пустое состояние в одном стеке: пустая медиатека не должна
     * показывать просто пустое поле. */
    GtkWidget *list_stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(list_stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_add_named(GTK_STACK(list_stack), view_tracklist_get_widget(tv->list), "list");
    AdwStatusPage *empty = ADW_STATUS_PAGE(adw_status_page_new());
    adw_status_page_set_icon_name(empty, singles_only ? "audio-x-generic-symbolic"
                                                      : "folder-music-symbolic");
    adw_status_page_set_title(empty, singles_only ? _("Нет синглов") : _("Нет треков"));
    adw_status_page_set_description(empty,
        _("Добавьте музыку в папку «Музыка» или обновите медиатеку."));
    gtk_stack_add_named(GTK_STACK(list_stack), GTK_WIDGET(empty), "empty");
    gtk_stack_set_visible_child_name(GTK_STACK(list_stack), "empty");
    tv->list_stack = list_stack;
    adw_toolbar_view_set_content(toolbar_view, list_stack);

    AdwNavigationPage *root = adw_navigation_page_new(GTK_WIDGET(toolbar_view),
                                                      singles_only ? _("Синглы") : _("Треки"));
    /* Список треков участвует в подсветке играющего трека. */
    g_object_set_data(G_OBJECT(root), "playing-tracklist", tv->list);
    tv->root = root;
    tv->nav = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
    adw_navigation_view_add(tv->nav, root);
    return tv;
}

GtkWidget *tab_tracks_get_widget(TabTracks *tv) {
    return GTK_WIDGET(tv->nav);
}

void tab_tracks_set_tracks(TabTracks *tv, GPtrArray *tracks) {
    if (tv->tracks) g_ptr_array_unref(tv->tracks);
    tv->tracks = tracks ? g_ptr_array_ref(tracks) : NULL;

    /* Что показываем: в разделе «Синглы» — только треки без альбома. Полная
     * медиатека (tv->tracks) при этом сохраняется для страниц альбома/исполнителя. */
    if (tv->display) g_ptr_array_unref(tv->display);
    if (!tracks) {
        tv->display = NULL;
    } else if (!tv->singles_only) {
        tv->display = g_ptr_array_ref(tracks);
    } else {
        tv->display = g_ptr_array_new();
        for (guint i = 0; i < tracks->len; i++) {
            Track *t = g_ptr_array_index(tracks, i);
            if (track_is_single(t)) g_ptr_array_add(tv->display, t);
        }
    }

    view_tracklist_set_tracks(tv->list, tv->display);
    Track *cur = player_get_current_track(tv->player);
    view_tracklist_set_playing_uri(tv->list, cur ? cur->uri : NULL);
    gtk_widget_set_sensitive(tv->play_btn, tv->display && tv->display->len > 0);
    /* Пусто (нет медиатеки или нет синглов) — показываем подсказку. */
    gtk_stack_set_visible_child_name(GTK_STACK(tv->list_stack),
        (tv->display && tv->display->len > 0) ? "list" : "empty");
    ui_content_header_set_count(tv->title_widget,
        tv->singles_only ? _("Синглы") : _("Треки"),
        tv->display ? tv->display->len : 0);
}

/* Страница альбома кладётся в стек этого раздела: раздел «Треки» не
 * переключается. */
static void push_album_page(TabTracks *tv, const char *album, const char *album_artist) {
    GtkListBox *sublist = NULL;
    AdwNavigationPage *page = view_album_details_create(tv->player, tv->tracks,
                                                       album, album_artist, &sublist);
    if (page) ui_navigation_push_limited(tv->nav, page);
}

/* Обёртка под ViewArtistDetailsOpenAlbumFn: альбом со страницы исполнителя открывается в
 * этом же стеке, страница исполнителя остаётся в истории. */
static void on_open_album_for_artist(const char *album, const char *album_artist,
                                     gpointer user_data) {
    push_album_page(user_data, album, album_artist);
}

void tab_tracks_open_album(TabTracks *tv, const char *album, const char *album_artist) {
    if (!tv->tracks || !album || !*album) return;
    push_album_page(tv, album, album_artist);
}

void tab_tracks_open_artist(TabTracks *tv, const char *artist) {
    if (!tv || !tv->tracks) return;
    view_artist_details_open(tv->nav, tv->player, tv->tracks, artist,
                            on_open_album_for_artist, tv);
}

void tab_tracks_refresh_playing(TabTracks *tv, const char *playing_uri) {
    AdwNavigationPage *top = adw_navigation_view_get_visible_page(tv->nav);
    if (!top) return;
    GtkWidget *page = GTK_WIDGET(top);
    ViewTracklist *tl = g_object_get_data(G_OBJECT(page), "playing-tracklist");
    if (tl) view_tracklist_set_playing_uri(tl, playing_uri);
    ui_highlight_playing_on_page(page, playing_uri);
}

void tab_tracks_free(TabTracks *tv) {
    if (tv->tracks) g_ptr_array_unref(tv->tracks);
    if (tv->display) g_ptr_array_unref(tv->display);
    if (tv->controls) menu_viewcontrols_free(tv->controls);
    g_free(tv);
}

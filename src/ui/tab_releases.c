#include "tab_releases.h"
#include "view_album_details.h"
#include "view_artist_details.h"
#include "track.h"
#include "ui_helpers.h"

struct _TabReleases {
    Player *player;
    GPtrArray *tracks; /* полная медиатека: нужна для страниц альбома/исполнителя */
    AdwNavigationView *nav;
    AdwNavigationPage *root;
    ViewDiscography *discog;
    GtkWidget *title_widget;
    char *title;
    gboolean built;    /* содержимое построено под текущий снимок tracks */
};

static void tab_releases_build(TabReleases *rv);
static void on_tab_mapped(GtkWidget *widget, gpointer user_data);

/* Страница альбома кладётся в стек этой вкладки: раздел не переключается. */
static void push_album_page(TabReleases *rv, const char *album, const char *album_artist) {
    GtkListBox *sublist = NULL;
    AdwNavigationPage *page = view_album_details_create(rv->player, rv->tracks,
                                                       album, album_artist, &sublist);
    if (page) ui_navigation_push_limited(rv->nav, page);
}

/* Обёртка под ViewDiscographyOpenAlbumFn: клик по строке-заголовку альбома в списке
 * релизов открывает альбом в этом же стеке. */
static void on_open_album_for_releases(const char *album, const char *album_artist,
                                       gpointer user_data) {
    push_album_page(user_data, album, album_artist);
}

/* Обёртка под ViewArtistDetailsOpenAlbumFn: альбом со страницы исполнителя открывается в
 * этом же стеке, страница исполнителя остаётся в истории. */
static void on_open_album_for_artist(const char *album, const char *album_artist,
                                     gpointer user_data) {
    push_album_page(user_data, album, album_artist);
}

TabReleases *tab_releases_new(Player *player, AdwOverlaySplitView *split_view,
                                const char *title, ViewDiscographySortMode sort_mode) {
    TabReleases *rv = g_new0(TabReleases, 1);
    rv->player = player;
    rv->title = g_strdup(title);
    rv->discog = view_discography_new(player, sort_mode, on_open_album_for_releases, rv);

    GtkWidget *hb = ui_create_content_header(split_view);
    rv->title_widget = ui_content_header_title(hb, title);
    /* Управление списком релизов (тип + сортировка) живёт в шапке. */
    adw_header_bar_pack_end(ADW_HEADER_BAR(hb),
                            view_discography_get_controls(rv->discog));

    AdwToolbarView *tv = ADW_TOOLBAR_VIEW(adw_toolbar_view_new());
    /* Класс .view не ставим: он делает фон вкладки цветом view_bg, из-за чего
     * карточки релизов (полупрозрачный @card_bg_color) выглядят темнее, чем
     * такие же карточки на странице альбома (там фон — window_bg). */
    adw_toolbar_view_set_top_bar_style(tv, ADW_TOOLBAR_FLAT);
    adw_toolbar_view_add_top_bar(tv, hb);
    adw_toolbar_view_set_content(tv, view_discography_get_widget(rv->discog));

    AdwNavigationPage *root = adw_navigation_page_new(GTK_WIDGET(tv), title);
    rv->root = root;
    rv->nav = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
    adw_navigation_view_add(rv->nav, root);
    /* Ленивое построение: содержимое релизов создаётся при первом показе вкладки
     * (см. tab_releases_set_tracks). */
    g_signal_connect(rv->nav, "map", G_CALLBACK(on_tab_mapped), rv);
    return rv;
}

GtkWidget *tab_releases_get_widget(TabReleases *rv) {
    return GTK_WIDGET(rv->nav);
}

void tab_releases_set_tracks(TabReleases *rv, GPtrArray *tracks) {
    if (rv->tracks) g_ptr_array_unref(rv->tracks);
    rv->tracks = tracks ? g_ptr_array_ref(tracks) : NULL;
    rv->built = FALSE;

    /* Список релизов строит по строке-виджету на каждый трек медиатеки — это
     * самый тяжёлый по памяти раздел. Обе вкладки релизов («Недавно добавленные»
     * и «Новые релизы») находятся в стеке, но видима всегда только одна, поэтому
     * строим содержимое лишь когда вкладка впервые показана (см. on_tab_mapped):
     * скрытая вкладка держит только снимок треков и не раздувает пик памяти. */
    if (gtk_widget_get_mapped(GTK_WIDGET(rv->nav))) {
        tab_releases_build(rv);
    }
}

/* Перестраивает содержимое вкладки из текущего снимка треков. Вызывается при
 * смене медиатеки (если вкладка видима) и при первом её показе. */
static void tab_releases_build(TabReleases *rv) {
    /* Альбомы медиатеки и её синглы: artist == NULL — фильтр по исполнителю не
     * применяется, у синглов в подписи показывается исполнитель трека. */
    GPtrArray *albums = rv->tracks ? view_discography_collect_albums(rv->tracks, NULL)
                                   : g_ptr_array_new_with_free_func(view_discography_album_entry_free);
    GPtrArray *singles = g_ptr_array_new();
    if (rv->tracks) {
        for (guint i = 0; i < rv->tracks->len; i++) {
            Track *t = g_ptr_array_index(rv->tracks, i);
            if (track_is_single(t)) g_ptr_array_add(singles, t);
        }
    }

    view_discography_set_entries(rv->discog, albums, singles, NULL);
    g_ptr_array_unref(albums);
    g_ptr_array_unref(singles);

    ui_content_header_set_count(rv->title_widget, rv->title,
                                view_discography_get_total(rv->discog));
    rv->built = TRUE;
}

static void on_tab_mapped(GtkWidget *widget, gpointer user_data) {
    (void)widget;
    TabReleases *rv = user_data;
    if (!rv->built) tab_releases_build(rv);
}

void tab_releases_refresh_playing(TabReleases *rv, const char *playing_uri) {
    AdwNavigationPage *top = adw_navigation_view_get_visible_page(rv->nav);
    if (!top) return;
    if (top == rv->root) {
        view_discography_refresh_playing(rv->discog, playing_uri);
    } else {
        /* Вложенные страницы (альбом, исполнитель) держат свои списки строк. */
        ui_highlight_playing_on_page(GTK_WIDGET(top), playing_uri);
    }
}

void tab_releases_open_album(TabReleases *rv, const char *album, const char *album_artist) {
    if (!rv || !rv->tracks || !album || !*album) return;
    /* Возвращаемся к списку, чтобы меню не плодило вложенные страницы. */
    if (rv->root) adw_navigation_view_pop_to_page(rv->nav, rv->root);
    push_album_page(rv, album, album_artist);
}

void tab_releases_open_artist(TabReleases *rv, const char *artist) {
    if (!rv || !rv->tracks) return;
    view_artist_details_open(rv->nav, rv->player, rv->tracks, artist,
                            on_open_album_for_artist, rv);
}

void tab_releases_free(TabReleases *rv) {
    if (!rv) return;
    if (rv->tracks) g_ptr_array_unref(rv->tracks);
    view_discography_free(rv->discog);
    g_free(rv->title);
    g_free(rv);
}

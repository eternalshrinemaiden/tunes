#include "view_artist_details.h"
#include "view_discography.h"
#include "view_album_details.h"
#include "stats.h"
#include "track.h"
#include "view_tracklist.h"
#include "menu_track.h"
#include "ui_helpers.h"

#include <glib/gi18n.h>
#include <string.h>

#define HERO_COVER_SIZE 180
#define CARD_COVER_SIZE 150

/* ===== карточка альбома для горизонтальной полки ===== */

static void on_album_card_clicked(GtkButton *btn, gpointer user_data) {
    (void)user_data;
    const char *album = g_object_get_data(G_OBJECT(btn), "album");
    const char *album_artist = g_object_get_data(G_OBJECT(btn), "album-artist");
    ViewArtistDetailsOpenAlbumFn fn = g_object_get_data(G_OBJECT(btn), "open-fn");
    gpointer data = g_object_get_data(G_OBJECT(btn), "open-data");
    if (fn && album && *album) fn(album, album_artist, data);
}

static GtkWidget *create_album_card(const char *album, const char *album_artist,
                                    const char *cover_path, guint year,
                                    ViewArtistDetailsOpenAlbumFn on_open_album, gpointer user_data) {
    GtkWidget *btn = gtk_button_new();
    gtk_widget_add_css_class(btn, "flat");
    gtk_widget_set_valign(btn, GTK_ALIGN_START);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_size_request(box, CARD_COVER_SIZE + 12, -1);
    gtk_box_append(GTK_BOX(box), ui_create_cover_widget(cover_path, CARD_COVER_SIZE));

    GtkWidget *title = gtk_label_new(album ? track_display_album(album) : "");
    gtk_label_set_xalign(GTK_LABEL(title), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(title), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(title), (CARD_COVER_SIZE + 12) / 8);
    gtk_box_append(GTK_BOX(box), title);

    if (year > 0) {
        char *ys = g_strdup_printf("%u", year);
        GtkWidget *year_lbl = gtk_label_new(ys);
        g_free(ys);
        gtk_label_set_xalign(GTK_LABEL(year_lbl), 0.0f);
        gtk_widget_add_css_class(year_lbl, "dim-label");
        gtk_widget_add_css_class(year_lbl, "caption");
        gtk_box_append(GTK_BOX(box), year_lbl);
    }

    gtk_button_set_child(GTK_BUTTON(btn), box);
    g_object_set_data_full(G_OBJECT(btn), "album", g_strdup(album ? album : ""), g_free);
    g_object_set_data_full(G_OBJECT(btn), "album-artist",
                           g_strdup(album_artist ? album_artist : ""), g_free);
    g_object_set_data(G_OBJECT(btn), "open-fn", (gpointer)on_open_album);
    g_object_set_data(G_OBJECT(btn), "open-data", user_data);
    g_signal_connect(btn, "clicked", G_CALLBACK(on_album_card_clicked), NULL);
    return btn;
}

/* ===== заголовок-раздел с горизонтальной полкой карточек ===== */

/* Заголовок секции: название слева и серая кнопка «Показать все» со стрелкой
 * справа (как в разделе «Жанры»). Кнопку возвращает out_showall. */
static GtkWidget *build_section_header(const char *title, GtkWidget **out_showall) {
    GtkWidget *header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);

    GtkWidget *lbl = gtk_label_new(title);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
    gtk_widget_add_css_class(lbl, "title-4");
    gtk_widget_set_hexpand(lbl, TRUE);
    gtk_box_append(GTK_BOX(header), lbl);

    GtkWidget *btn = gtk_button_new();
    gtk_widget_add_css_class(btn, "flat");
    gtk_widget_set_valign(btn, GTK_ALIGN_CENTER);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *slbl = gtk_label_new(_("Показать все"));
    gtk_widget_add_css_class(slbl, "dim-label");
    GtkWidget *arrow = gtk_image_new_from_icon_name("go-next-symbolic");
    gtk_widget_add_css_class(arrow, "dim-label");
    gtk_box_append(GTK_BOX(box), slbl);
    gtk_box_append(GTK_BOX(box), arrow);
    gtk_button_set_child(GTK_BUTTON(btn), box);
    gtk_box_append(GTK_BOX(header), btn);

    if (out_showall) *out_showall = btn;
    return header;
}

static GtkWidget *shelf_new(const char *title, GtkWidget **out_row, GtkWidget **out_showall) {
    GtkWidget *section = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_box_append(GTK_BOX(section), build_section_header(title, out_showall));

    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER);
    gtk_widget_set_vexpand(scrolled, FALSE);

    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), row);
    gtk_box_append(GTK_BOX(section), scrolled);

    *out_row = row;
    return section;
}

/* ===== популярные треки ===== */

static gint compare_popular(gconstpointer a, gconstpointer b, gpointer user_data) {
    (void)user_data;
    const Track *t1 = *(const Track *const *)a;
    const Track *t2 = *(const Track *const *)b;

    guint p1 = stats_get_plays(t1->uri);
    guint p2 = stats_get_plays(t2->uri);
    if (p1 != p2) return (p1 < p2) ? 1 : -1; /* больше прослушиваний — выше */

    int c = g_strcmp0(t1->album, t2->album);
    if (c != 0) return c;
    if (t1->disc_number != t2->disc_number) return (t1->disc_number < t2->disc_number) ? -1 : 1;
    if (t1->track_number != t2->track_number) return (t1->track_number < t2->track_number) ? -1 : 1;
    return 0;
}

static void on_popular_activated(GtkListBox *box, GtkListBoxRow *row, gpointer user_data) {
    Player *player = user_data;
    GPtrArray *tracks = g_object_get_data(G_OBJECT(box), "context-tracks");
    if (!tracks) return;

    gpointer idx = g_object_get_data(G_OBJECT(row), "context-index");
    if (!idx) return;
    int index = (int)GPOINTER_TO_UINT(idx) - 1;
    if (index < 0 || index >= (int)tracks->len) return;
    player_set_queue_and_play(player, tracks, index);
}

static int index_of_track(GPtrArray *tracks, Track *t) {
    for (guint i = 0; i < tracks->len; i++) {
        if (g_ptr_array_index(tracks, i) == t) return (int)i;
    }
    return -1;
}

/* Число с разделителем разрядов тонким пробелом: 1234567 -> «1 234 567». */
static char *format_play_count(guint n) {
    char *raw = g_strdup_printf("%u", n);
    GString *out = g_string_new(NULL);
    int len = (int)strlen(raw);
    for (int i = 0; i < len; i++) {
        if (i > 0 && (len - i) % 3 == 0) g_string_append_c(out, ' ');
        g_string_append_c(out, raw[i]);
    }
    g_free(raw);
    return g_string_free(out, FALSE);
}

static GtkWidget *create_popular_row(Player *player, Track *t, guint number,
                                     guint index_in_bucket, const char *playing_uri) {
    AdwActionRow *row = ADW_ACTION_ROW(adw_action_row_new());
    adw_preferences_row_set_use_markup(ADW_PREFERENCES_ROW(row), FALSE);
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), t->title ? t->title : _("Без названия"));
    adw_action_row_set_title_lines(row, 1);

    const char *sub = track_is_single(t) ? t->artist : t->album;
    if (sub && *sub) {
        adw_action_row_set_subtitle(row, sub);
        adw_action_row_set_subtitle_lines(row, 1);
    }

    char num_str[16];
    g_snprintf(num_str, sizeof num_str, "%u", number);
    GtkWidget *num_lbl = gtk_label_new(num_str);
    gtk_widget_set_size_request(num_lbl, 28, -1);
    gtk_label_set_xalign(GTK_LABEL(num_lbl), 0.5);
    gtk_widget_add_css_class(num_lbl, "dim-label");
    gtk_widget_add_css_class(num_lbl, "numeric");
    adw_action_row_add_prefix(row, num_lbl);

    /* Число прослушиваний трека (по локальной статистике). */
    GtkWidget *plays_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_set_valign(plays_box, GTK_ALIGN_CENTER);
    GtkWidget *plays_icon = gtk_image_new_from_icon_name("media-playback-start-symbolic");
    gtk_image_set_pixel_size(GTK_IMAGE(plays_icon), 12);
    gtk_widget_add_css_class(plays_icon, "dim-label");
    char *plays_str = format_play_count(stats_get_plays(t->uri));
    GtkWidget *plays_lbl = gtk_label_new(plays_str);
    g_free(plays_str);
    gtk_widget_add_css_class(plays_lbl, "dim-label");
    gtk_widget_add_css_class(plays_lbl, "numeric");
    gtk_box_append(GTK_BOX(plays_box), plays_icon);
    gtk_box_append(GTK_BOX(plays_box), plays_lbl);
    gtk_widget_set_tooltip_text(plays_box, _("Прослушиваний"));
    adw_action_row_add_suffix(row, plays_box);

    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), TRUE);
    g_object_set_data(G_OBJECT(row), "track", t);
    g_object_set_data(G_OBJECT(row), "context-index", GUINT_TO_POINTER(index_in_bucket + 1));

    if (playing_uri && g_strcmp0(t->uri, playing_uri) == 0) {
        ui_set_row_playing(row, TRUE);
    }

    menu_track_attach(GTK_WIDGET(row), t, MENU_TRACK_CONTEXT_ARTIST, player);
    return GTK_WIDGET(row);
}

/* ===== шапка: круглая обложка ===== */

static GtkWidget *create_round_cover_box(const char *cover_path, int size) {
    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    /* Минимальную ширину не задаём (только высоту), чтобы страница не раздувала
     * минимум AdwOverlaySplitView на узком окне. */
    gtk_widget_set_size_request(card, 0, size);
    gtk_widget_set_halign(card, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(card, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(card, FALSE);
    gtk_widget_set_vexpand(card, FALSE);
    gtk_widget_set_overflow(card, GTK_OVERFLOW_HIDDEN);
    ui_make_cover_round(card);

    GdkTexture *tex = cover_path ? ui_create_cover_texture(cover_path, size) : NULL;
    if (tex) {
        GtkWidget *aspect = gtk_aspect_frame_new(0.5f, 0.5f, 1.0f, FALSE);
        GtkWidget *pic = gtk_picture_new_for_paintable(GDK_PAINTABLE(tex));
        g_object_unref(tex);
        gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_CONTAIN);
        gtk_picture_set_can_shrink(GTK_PICTURE(pic), TRUE);
        gtk_aspect_frame_set_child(GTK_ASPECT_FRAME(aspect), pic);
        gtk_box_append(GTK_BOX(card), aspect);
        return card;
    }

    GtkWidget *icon = gtk_image_new_from_icon_name("system-users-symbolic");
    gtk_image_set_pixel_size(GTK_IMAGE(icon), size / 2);
    gtk_widget_set_valign(icon, GTK_ALIGN_CENTER);
    gtk_widget_set_vexpand(icon, TRUE);
    gtk_widget_add_css_class(icon, "dim-label");
    gtk_box_append(GTK_BOX(card), icon);

    return card;
}

/* ===== вспомогательные данные страницы ===== */

static void on_play_all_clicked(GtkButton *btn, gpointer user_data) {
    (void)user_data;
    Player *player = g_object_get_data(G_OBJECT(btn), "player");
    GPtrArray *tracks = g_object_get_data(G_OBJECT(btn), "tracks");
    if (player && tracks && tracks->len > 0) {
        player_set_queue_and_play(player, tracks, 0);
    }
}

typedef struct {
    char *album;
    char *album_artist;
    char *cover;
    guint year;
} AlbumCard;

static void album_card_free(gpointer data) {
    AlbumCard *ac = data;
    g_free(ac->album);
    g_free(ac->album_artist);
    g_free(ac->cover);
    g_free(ac);
}

/* Группирует альбомы по паре (название, album_artist), дозаполняя обложку/год
 * из треков. only_album_artist: TRUE — только альбомы самого исполнителя,
 * FALSE — только альбомы других (участие). */
static GPtrArray *collect_albums(GPtrArray *tracks, const char *artist,
                                 gboolean only_album_artist) {
    GPtrArray *out = g_ptr_array_new_with_free_func(album_card_free);
    GHashTable *by_key = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);

    for (guint i = 0; i < tracks->len; i++) {
        Track *t = g_ptr_array_index(tracks, i);
        if (track_is_single(t)) continue;

        gboolean is_owner = g_strcmp0(t->album_artist, artist) == 0;
        if (is_owner != only_album_artist) continue;

        char *key = g_strdup_printf("%s\x1f%s",
                                    t->album ? t->album : "",
                                    t->album_artist ? t->album_artist : "");
        AlbumCard *ac = g_hash_table_lookup(by_key, key);
        if (!ac) {
            ac = g_new0(AlbumCard, 1);
            ac->album = g_strdup(t->album);
            ac->album_artist = g_strdup(t->album_artist);
            ac->cover = g_strdup(t->cover_path);
            ac->year = t->year;
            g_hash_table_insert(by_key, key, ac);
            g_ptr_array_add(out, ac);
        } else {
            if ((!ac->cover || !*ac->cover) && t->cover_path && *t->cover_path) {
                g_free(ac->cover);
                ac->cover = g_strdup(t->cover_path);
            }
            if (ac->year == 0 && t->year > 0) ac->year = t->year;
            g_free(key);
        }
    }
    g_hash_table_destroy(by_key);
    return out;
}

static const char *best_artist_cover(GPtrArray *tracks, const char *artist) {
    const char *fallback = NULL;
    for (guint i = 0; i < tracks->len; i++) {
        Track *t = g_ptr_array_index(tracks, i);
        if (!t->cover_path || !*t->cover_path) continue;
        if (g_strcmp0(t->album_artist, artist) == 0) return t->cover_path;
        if (!fallback) fallback = t->cover_path;
    }
    return fallback;
}

/* ===== построение страницы ===== */

/* Собирает треки исполнителя из всей медиатеки так же, как раздел «Исполнители»:
 * исполнитель альбома и (если отличается) исполнитель трека, с учётом разбиения
 * тегов. Возвращает GPtrArray<Track*> (заимствованные треки). */
static GPtrArray *collect_artist_tracks(GPtrArray *all_tracks, const char *artist) {
    GPtrArray *bucket = g_ptr_array_new();
    for (guint i = 0; i < all_tracks->len; i++) {
        Track *t = g_ptr_array_index(all_tracks, i);
        gboolean match = track_tag_has_artist(t->album_artist, artist);
        if (!match && g_strcmp0(t->artist, t->album_artist) != 0) {
            match = track_tag_has_artist(t->artist, artist);
        }
        if (match) g_ptr_array_add(bucket, t);
    }
    return bucket;
}

/* Обновление подсветки играющего трека на виртуализированной дискографии. */
static void on_discography_playing_refresh(gpointer data, const char *playing_uri) {
    view_discography_refresh_playing(data, playing_uri);
}

/* Собирает и кладёт в стек раздела страницу полной дискографии. */
static void push_discography_page(Player *player, AdwNavigationView *nav,
                                  GPtrArray *all_tracks, const char *artist,
                                  GPtrArray *albums, GPtrArray *singles,
                                  ViewArtistDetailsOpenAlbumFn on_open_album, gpointer on_open_data) {
    ViewDiscography *dv = view_discography_new(player, DISCOGRAPHY_SORT_RELEASE,
                                               on_open_album, on_open_data);
    view_discography_set_entries(dv, albums, singles, artist);

    AdwToolbarView *tv = ADW_TOOLBAR_VIEW(adw_toolbar_view_new());
    AdwHeaderBar *hb = ADW_HEADER_BAR(adw_header_bar_new());
    adw_header_bar_set_show_start_title_buttons(hb, FALSE);
    /* Управление списком релизов (тип + сортировка) живёт в шапке. */
    adw_header_bar_pack_end(hb, view_discography_get_controls(dv));
    adw_toolbar_view_add_top_bar(tv, GTK_WIDGET(hb));
    adw_toolbar_view_set_content(tv, view_discography_get_widget(dv));

    char *page_title = g_strdup_printf(_("Дискография · %s"), artist);
    AdwNavigationPage *page = adw_navigation_page_new(GTK_WIDGET(tv), page_title);
    g_free(page_title);

    /* Виджет списка живёт на странице, а строкам нужны исходные Track*: пока
     * страница жива, держим и список, и ссылку на массив треков. */
    g_object_set_data_full(G_OBJECT(page), "discography-view", dv,
                           (GDestroyNotify)view_discography_free);
    /* Дискография виртуализирована (GtkListView), поэтому подсветку играющего
     * трека обновляем колбэком, а не через "playing-listboxes". */
    ui_set_playing_refresh(GTK_WIDGET(page), on_discography_playing_refresh, dv);
    ui_pin_tracks_reference(GTK_WIDGET(page), all_tracks);
    ui_navigation_push_limited(nav, page);
}

/* ===== страница «все треки исполнителя» ===== */

static void push_all_tracks_page(Player *player, AdwNavigationView *nav,
                                 GPtrArray *all_tracks, const char *artist,
                                 GPtrArray *artist_tracks) {
    /* Все треки, отсортированные по популярности. */
    GPtrArray *sorted = g_ptr_array_new();
    for (guint i = 0; i < artist_tracks->len; i++) {
        g_ptr_array_add(sorted, g_ptr_array_index(artist_tracks, i));
    }
    g_ptr_array_sort_with_data(sorted, compare_popular, NULL);

    ViewTracklistConfig cfg = {
        .context = MENU_TRACK_CONTEXT_ARTIST,
        .compact = FALSE,
        .reorderable = FALSE,
        .controls = NULL,
        .on_activate = NULL,
        .on_reorder = NULL,
        .user_data = NULL,
    };
    ViewTracklist *tl = view_tracklist_new(player, &cfg);
    view_tracklist_set_tracks(tl, sorted); /* список удерживает ссылку на массив */
    g_ptr_array_unref(sorted);

    AdwToolbarView *tv = ADW_TOOLBAR_VIEW(adw_toolbar_view_new());
    AdwHeaderBar *hb = ADW_HEADER_BAR(adw_header_bar_new());
    adw_header_bar_set_show_start_title_buttons(hb, FALSE);
    adw_toolbar_view_add_top_bar(tv, GTK_WIDGET(hb));
    adw_toolbar_view_set_content(tv, view_tracklist_get_widget(tl));

    char *page_title = g_strdup_printf(_("Все треки · %s"), artist);
    AdwNavigationPage *page = adw_navigation_page_new(GTK_WIDGET(tv), page_title);
    g_free(page_title);

    ui_pin_tracks_reference(GTK_WIDGET(page), all_tracks);
    ui_navigation_push_limited(nav, page);
}

/* ===== страница «все альбомы с участием» ===== */

static void push_features_page(AdwNavigationView *nav, GPtrArray *all_tracks,
                               const char *artist, GPtrArray *features,
                               ViewArtistDetailsOpenAlbumFn on_open_album, gpointer user_data) {
    GtkWidget *wrap = adw_wrap_box_new();
    gtk_orientable_set_orientation(GTK_ORIENTABLE(wrap), GTK_ORIENTATION_HORIZONTAL);
    adw_wrap_box_set_child_spacing(ADW_WRAP_BOX(wrap), 12);
    adw_wrap_box_set_line_spacing(ADW_WRAP_BOX(wrap), 12);
    gtk_widget_set_margin_top(wrap, 16);
    gtk_widget_set_margin_bottom(wrap, 16);
    gtk_widget_set_margin_start(wrap, 16);
    gtk_widget_set_margin_end(wrap, 16);

    for (guint i = 0; i < features->len; i++) {
        AlbumCard *ac = g_ptr_array_index(features, i);
        adw_wrap_box_append(ADW_WRAP_BOX(wrap),
                            create_album_card(ac->album, ac->album_artist, ac->cover,
                                              ac->year, on_open_album, user_data));
    }

    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), wrap);
    /* Резерв под нижним плеер-баром: страница «с участием» — страничный скролл. */
    ui_add_bottom_inset(wrap);

    AdwToolbarView *tv = ADW_TOOLBAR_VIEW(adw_toolbar_view_new());
    AdwHeaderBar *hb = ADW_HEADER_BAR(adw_header_bar_new());
    adw_header_bar_set_show_start_title_buttons(hb, FALSE);
    adw_toolbar_view_add_top_bar(tv, GTK_WIDGET(hb));
    adw_toolbar_view_set_content(tv, scroll);

    char *page_title = g_strdup_printf(_("С участием · %s"), artist);
    AdwNavigationPage *page = adw_navigation_page_new(GTK_WIDGET(tv), page_title);
    g_free(page_title);

    ui_pin_tracks_reference(GTK_WIDGET(page), all_tracks);
    ui_navigation_push_limited(nav, page);
}

/* ===== состояние страницы исполнителя для кнопок «Показать все» ===== */

typedef struct {
    Player *player;
    AdwNavigationView *nav;
    GPtrArray *all_tracks;     /* заимствован (у страницы есть ссылка-пин) */
    GPtrArray *artist_tracks;  /* заимствован (у страницы есть ссылка) */
    GPtrArray *own_albums;     /* ViewDiscographyAlbumEntry* (владеет) */
    GPtrArray *features;       /* AlbumCard* (владеет) */
    GPtrArray *singles;        /* Track* (владеет массивом) */
    char *artist;
    ViewArtistDetailsOpenAlbumFn on_open_album;
    gpointer on_open_data;
} ArtistPageState;

static void artist_page_state_free(gpointer data) {
    ArtistPageState *st = data;
    g_free(st->artist);
    if (st->own_albums) g_ptr_array_unref(st->own_albums);
    if (st->features) g_ptr_array_unref(st->features);
    if (st->singles) g_ptr_array_unref(st->singles);
    g_free(st);
}

static void on_show_all_popular(GtkButton *btn, gpointer user_data) {
    (void)btn;
    ArtistPageState *st = user_data;
    push_all_tracks_page(st->player, st->nav, st->all_tracks, st->artist, st->artist_tracks);
}

static void on_show_all_discography(GtkButton *btn, gpointer user_data) {
    (void)btn;
    ArtistPageState *st = user_data;
    push_discography_page(st->player, st->nav, st->all_tracks, st->artist,
                          st->own_albums, st->singles,
                          st->on_open_album, st->on_open_data);
}

static void on_show_all_features(GtkButton *btn, gpointer user_data) {
    (void)btn;
    ArtistPageState *st = user_data;
    push_features_page(st->nav, st->all_tracks, st->artist, st->features,
                       st->on_open_album, st->on_open_data);
}

void view_artist_details_open(AdwNavigationView *nav, Player *player,
                             GPtrArray *all_tracks, const char *artist,
                             ViewArtistDetailsOpenAlbumFn on_open_album, gpointer user_data) {
    if (!nav || !all_tracks || !artist || !*artist) return;

    GPtrArray *bucket = collect_artist_tracks(all_tracks, artist);
    if (bucket->len > 0) {
        AdwNavigationPage *page = view_artist_details_create(nav, player, bucket, all_tracks,
                                                            artist, on_open_album, user_data);
        if (page) ui_navigation_push_limited(nav, page);
    }
    g_ptr_array_unref(bucket);
}

AdwNavigationPage *view_artist_details_create(AdwNavigationView *nav,
                                             Player *player,
                                             GPtrArray *artist_tracks,
                                             GPtrArray *all_tracks,
                                             const char *artist,
                                             ViewArtistDetailsOpenAlbumFn on_open_album,
                                             gpointer user_data) {
    if (!artist_tracks || artist_tracks->len == 0 || !artist) return NULL;

    GPtrArray *own_entries = view_discography_collect_albums(artist_tracks, artist);
    GPtrArray *features = collect_albums(artist_tracks, artist, FALSE);

    /* Синглы — треки исполнителя без альбома. */
    GPtrArray *singles = g_ptr_array_new();
    for (guint i = 0; i < artist_tracks->len; i++) {
        Track *t = g_ptr_array_index(artist_tracks, i);
        if (track_is_single(t)) g_ptr_array_add(singles, t);
    }

    /* Популярное: до пяти треков по числу прослушиваний. */
    GPtrArray *popular = g_ptr_array_new();
    for (guint i = 0; i < artist_tracks->len; i++) {
        g_ptr_array_add(popular, g_ptr_array_index(artist_tracks, i));
    }
    g_ptr_array_sort_with_data(popular, compare_popular, NULL);
    if (popular->len > 5) g_ptr_array_set_size(popular, 5);

    GtkWidget *outer_scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(outer_scroll),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    GtkWidget *clamp = adw_clamp_new();
    adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 900);
    adw_clamp_set_tightening_threshold(ADW_CLAMP(clamp), 500);
    gtk_widget_set_margin_top(clamp, 24);
    gtk_widget_set_margin_bottom(clamp, 24);
    gtk_widget_set_margin_start(clamp, 16);
    gtk_widget_set_margin_end(clamp, 16);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 28);

    /* Шапка. */
    GtkWidget *hero = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 28);
    GtkWidget *meta = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_valign(meta, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(meta, TRUE);

    GtkWidget *kind_lbl = gtk_label_new(_("Исполнитель"));
    gtk_label_set_xalign(GTK_LABEL(kind_lbl), 0.0f);
    gtk_widget_add_css_class(kind_lbl, "dim-label");
    gtk_widget_add_css_class(kind_lbl, "caption-heading");
    gtk_box_append(GTK_BOX(meta), kind_lbl);

    GtkWidget *title_lbl = gtk_label_new(artist);
    gtk_label_set_xalign(GTK_LABEL(title_lbl), 0.0f);
    gtk_label_set_wrap(GTK_LABEL(title_lbl), TRUE);
    gtk_label_set_wrap_mode(GTK_LABEL(title_lbl), PANGO_WRAP_WORD_CHAR);
    gtk_widget_add_css_class(title_lbl, "title-1");
    gtk_box_append(GTK_BOX(meta), title_lbl);

    char *counts = g_strdup_printf(_("%u трек(ов) · %u альбом(ов)"),
                                   artist_tracks->len, own_entries->len);
    GtkWidget *counts_lbl = gtk_label_new(counts);
    g_free(counts);
    gtk_label_set_xalign(GTK_LABEL(counts_lbl), 0.0f);
    gtk_widget_add_css_class(counts_lbl, "dim-label");
    gtk_box_append(GTK_BOX(meta), counts_lbl);

    GtkWidget *play_btn = gtk_button_new_from_icon_name("media-playback-start-symbolic");
    gtk_widget_set_tooltip_text(play_btn, _("Воспроизвести"));
    gtk_widget_set_halign(play_btn, GTK_ALIGN_START);
    gtk_widget_add_css_class(play_btn, "suggested-action");
    gtk_widget_add_css_class(play_btn, "circular");
    g_object_set_data(G_OBJECT(play_btn), "player", player);
    g_object_set_data(G_OBJECT(play_btn), "tracks", artist_tracks);
    g_signal_connect(play_btn, "clicked", G_CALLBACK(on_play_all_clicked), NULL);

    /* «Воспроизвести» и «сердце» (пометка любимого исполнителя) в одном ряду. */
    GtkWidget *actions_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_halign(actions_row, GTK_ALIGN_START);
    gtk_widget_set_margin_top(actions_row, 12);
    gtk_box_append(GTK_BOX(actions_row), play_btn);

    GtkWidget *heart_btn = favorite_artist_button_new(artist);
    gtk_widget_add_css_class(heart_btn, "circular");
    gtk_widget_set_valign(heart_btn, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(actions_row), heart_btn);

    gtk_box_append(GTK_BOX(meta), actions_row);

    gtk_box_append(GTK_BOX(hero), meta);
    gtk_box_append(GTK_BOX(hero), create_round_cover_box(best_artist_cover(artist_tracks, artist),
                                                         HERO_COVER_SIZE));
    gtk_box_append(GTK_BOX(vbox), hero);

    /* Списки, в которых обновляется подсветка играющего трека. */
    GPtrArray *playing_lists = g_ptr_array_new(); /* заимствованные GtkListBox* */

    /* Состояние для кнопок «Показать все»: владеет массивами и живёт с page. */
    ArtistPageState *st = g_new0(ArtistPageState, 1);
    st->player = player;
    st->nav = nav;
    st->all_tracks = all_tracks ? all_tracks : artist_tracks;
    st->artist_tracks = artist_tracks;
    st->own_albums = own_entries;
    st->features = features;
    st->singles = singles;
    st->artist = g_strdup(artist);
    st->on_open_album = on_open_album;
    st->on_open_data = user_data;

    Track *cur = player_get_current_track(player);
    const char *playing_uri = cur ? cur->uri : NULL;

    /* Популярное. Клик по треку запускает весь список треков исполнителя,
     * отсортированный по популярности (а не только видимую пятёрку). */
    GPtrArray *popular_all = g_ptr_array_new();
    for (guint i = 0; i < artist_tracks->len; i++) {
        g_ptr_array_add(popular_all, g_ptr_array_index(artist_tracks, i));
    }
    g_ptr_array_sort_with_data(popular_all, compare_popular, NULL);

    GtkWidget *pop_showall = NULL;
    gtk_box_append(GTK_BOX(vbox), build_section_header(_("Популярное"), &pop_showall));
    g_signal_connect(pop_showall, "clicked", G_CALLBACK(on_show_all_popular), st);

    GtkListBox *pop_list = GTK_LIST_BOX(gtk_list_box_new());
    gtk_widget_add_css_class(GTK_WIDGET(pop_list), "boxed-list");
    gtk_list_box_set_selection_mode(pop_list, GTK_SELECTION_NONE);
    g_object_set_data_full(G_OBJECT(pop_list), "context-tracks", popular_all,
                           (GDestroyNotify)g_ptr_array_unref);
    g_signal_connect(pop_list, "row-activated", G_CALLBACK(on_popular_activated), player);
    for (guint i = 0; i < popular->len; i++) {
        Track *t = g_ptr_array_index(popular, i);
        int pop_index = index_of_track(popular_all, t);
        if (pop_index < 0) continue;
        gtk_list_box_append(pop_list,
                            create_popular_row(player, t, i + 1, (guint)pop_index, playing_uri));
    }
    gtk_box_append(GTK_BOX(vbox), GTK_WIDGET(pop_list));
    g_ptr_array_add(playing_lists, pop_list);

    /* Дискография: четыре новейших альбома (включая EP). Полный список — на
     * отдельной странице по кнопке «Показать все». */
    if (own_entries->len > 0) {
        GtkWidget *disc_showall = NULL;
        gtk_box_append(GTK_BOX(vbox), build_section_header(_("Дискография"), &disc_showall));
        g_signal_connect(disc_showall, "clicked", G_CALLBACK(on_show_all_discography), st);

        GPtrArray *newest = g_ptr_array_new();
        for (guint i = 0; i < own_entries->len; i++) {
            g_ptr_array_add(newest, g_ptr_array_index(own_entries, i));
        }
        g_ptr_array_sort_with_data(newest, view_discography_compare_album_date, GINT_TO_POINTER(TRUE));
        if (newest->len > 4) g_ptr_array_set_size(newest, 4);

        GtkListBox *disc_list = GTK_LIST_BOX(gtk_list_box_new());
        gtk_widget_add_css_class(GTK_WIDGET(disc_list), "boxed-list");
        gtk_list_box_set_selection_mode(disc_list, GTK_SELECTION_NONE);
        g_signal_connect(disc_list, "row-activated",
                         G_CALLBACK(view_discography_album_row_activated), NULL);
        for (guint i = 0; i < newest->len; i++) {
            GtkWidget *r = view_discography_album_entry_row(g_ptr_array_index(newest, i));
            g_object_set_data(G_OBJECT(r), "open-fn", (gpointer)on_open_album);
            g_object_set_data(G_OBJECT(r), "open-data", user_data);
            gtk_list_box_append(disc_list, r);
        }
        g_ptr_array_unref(newest);
        gtk_box_append(GTK_BOX(vbox), GTK_WIDGET(disc_list));
    }

    /* С участием: альбомы других исполнителей, где он указан артистом трека. */
    if (features->len > 0) {
        GtkWidget *row = NULL;
        GtkWidget *feat_showall = NULL;
        GtkWidget *section = shelf_new(_("С участием"), &row, &feat_showall);
        g_signal_connect(feat_showall, "clicked", G_CALLBACK(on_show_all_features), st);
        for (guint i = 0; i < features->len; i++) {
            AlbumCard *ac = g_ptr_array_index(features, i);
            gtk_box_append(GTK_BOX(row),
                           create_album_card(ac->album, ac->album_artist, ac->cover, ac->year, on_open_album, user_data));
        }
        gtk_box_append(GTK_BOX(vbox), section);
    }

    adw_clamp_set_child(ADW_CLAMP(clamp), vbox);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(outer_scroll), clamp);
    /* Резерв под нижним плеер-баром: страница исполнителя — страничный скролл. */
    ui_add_bottom_inset(clamp);

    AdwToolbarView *tv = ADW_TOOLBAR_VIEW(adw_toolbar_view_new());
    AdwHeaderBar *hb = ADW_HEADER_BAR(adw_header_bar_new());
    adw_header_bar_set_show_start_title_buttons(hb, FALSE);
    adw_toolbar_view_add_top_bar(tv, GTK_WIDGET(hb));
    adw_toolbar_view_set_content(tv, outer_scroll);

    /* Цветной градиент из обложки исполнителя — тот же приём, что и на странице
     * альбома (см. color_page_wrap). */
    GtkWidget *page_overlay = color_page_wrap(
        GTK_WIDGET(tv),
        gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(outer_scroll)),
        best_artist_cover(artist_tracks, artist));

    AdwNavigationPage *page = adw_navigation_page_new(page_overlay, artist);

    /* Держим исходные массивы, пока жива страница: строки ссылаются на Track*. */
    ui_pin_tracks_reference(GTK_WIDGET(page),
                            all_tracks ? all_tracks : artist_tracks);
    /* Корзина треков исполнителя принадлежит индексу tab_artists и живёт до
     * пересканирования; страница держит собственную ссылку, чтобы «Популярное»
     * не осталось с висячим указателем после пересканирования. */
    g_object_set_data_full(G_OBJECT(page), "artist-tracks",
                           g_ptr_array_ref(artist_tracks), (GDestroyNotify)g_ptr_array_unref);
    g_object_set_data_full(G_OBJECT(page), "playing-listboxes",
                           playing_lists, (GDestroyNotify)g_ptr_array_unref);
    /* Состояние кнопок «Показать все» владеет дискографией, участиями и синглами. */
    g_object_set_data_full(G_OBJECT(page), "artist-page-state",
                           st, artist_page_state_free);

    g_ptr_array_unref(popular);
    return page;
}

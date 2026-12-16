#include "tab_albums.h"
#include "view_album_details.h"
#include "view_artist_details.h"
#include "favorites.h"
#include "media_browser.h"
#include "track.h"
#include "menu_track.h"
#include "ui_helpers.h"
#include "menu_viewcontrols.h"
#include <glib/gi18n.h>

#define TYPE_ALBUM_ITEM (album_item_get_type())
G_DECLARE_FINAL_TYPE(AlbumItem, album_item, MC, ALBUM_ITEM, GObject)

struct _AlbumItem {
    GObject parent_instance;
    char *album;
    char *artist;
    char *date;      /* ISO-дата релиза «ГГГГ[-ММ[-ДД]]» или NULL */
    char *cover_path;
};

G_DEFINE_FINAL_TYPE(AlbumItem, album_item, G_TYPE_OBJECT)

static void album_item_finalize(GObject *obj) {
    AlbumItem *self = MC_ALBUM_ITEM(obj);
    g_free(self->album);
    g_free(self->artist);
    g_free(self->date);
    g_free(self->cover_path);
    G_OBJECT_CLASS(album_item_parent_class)->finalize(obj);
}

static void album_item_class_init(AlbumItemClass *klass) {
    G_OBJECT_CLASS(klass)->finalize = album_item_finalize;
}

static void album_item_init(AlbumItem *self) {
    (void)self;
}

static AlbumItem *album_item_new(const char *album, const char *artist,
                                 const char *date, const char *cover_path) {
    AlbumItem *item = g_object_new(TYPE_ALBUM_ITEM, NULL);
    item->album = g_strdup(album);
    item->artist = g_strdup(artist);
    item->date = g_strdup(date);
    item->cover_path = g_strdup(cover_path);
    return item;
}

static const char *get_item_album(GObject *obj)  { return MC_ALBUM_ITEM(obj)->album; }
static const char *get_item_artist(GObject *obj) { return MC_ALBUM_ITEM(obj)->artist; }
static const char *get_item_cover(GObject *obj)  { return MC_ALBUM_ITEM(obj)->cover_path; }
static const char *get_item_date(GObject *obj)   { return MC_ALBUM_ITEM(obj)->date; }

struct _TabAlbums {
    Player *player;
    GPtrArray *tracks;
    gboolean liked_only; /* раздел «Любимые альбомы» — только помеченные */

    AdwNavigationView *nav;
    GListStore *store;
    MenuViewcontrols *controls;
    MediaBrowser *browser;

    GtkListBox *active_sublist;
    AdwNavigationPage *root; /* корневой список альбомов */
    GtkWidget *title_widget; /* титул шапки со счётчиком альбомов */
};

/* active_sublist указывает на список видимой/последней открытой страницы альбома.
 * Храним слабую ссылку: при вытеснении страницы из истории (см.
 * ui_navigation_push_limited) список уничтожается, и указатель сам станет NULL. */
static void tab_albums_set_active_sublist(TabAlbums *av, GtkListBox *list) {
    if (av->active_sublist == list) return;
    if (av->active_sublist) {
        g_object_remove_weak_pointer(G_OBJECT(av->active_sublist),
                                     (gpointer *)&av->active_sublist);
    }
    av->active_sublist = list;
    if (list) {
        g_object_add_weak_pointer(G_OBJECT(list), (gpointer *)&av->active_sublist);
    }
}

/* Страница альбома кладётся в стек этого раздела. Общий помощник для открытия
 * из карточки, меню трека и карточек страницы исполнителя. */
static void push_album_page(TabAlbums *av, const char *album, const char *album_artist) {
    GtkListBox *sublist = NULL;
    AdwNavigationPage *page = view_album_details_create(
        av->player, av->tracks, album, album_artist, &sublist);

    if (page) {
        tab_albums_set_active_sublist(av, sublist);
        ui_navigation_push_limited(av->nav, page);
    }
}

/* Обёртка под ViewArtistDetailsOpenAlbumFn: карточка альбома на странице исполнителя
 * открывается в этом же разделе, страница исполнителя остаётся в истории. */
static void on_open_album_for_artist(const char *album, const char *album_artist,
                                     gpointer user_data) {
    push_album_page(user_data, album, album_artist);
}

static void on_album_activated(GObject *item, gpointer user_data) {
    TabAlbums *av = user_data;
    AlbumItem *album = MC_ALBUM_ITEM(item);
    push_album_page(av, album->album, album->artist);
}

static void on_controls_changed(MenuViewcontrols *vc, gpointer user_data) {
    (void)vc;
    TabAlbums *av = user_data;
    media_browser_refresh(av->browser);
}

/* Перестраивает модель из текущего списка треков. В режиме «Любимые» в модель
 * попадают только помеченные альбомы, поэтому раздел обновляется и по событию
 * смены пометок (см. on_favorites_changed). */
static void rebuild_store(TabAlbums *av) {
    g_list_store_remove_all(av->store);
    if (!av->tracks) return;

    /* Альбом идентифицируется парой (название, album_artist): одноимённые
     * альбомы разных исполнителей не должны сливаться в одну запись. */
    GHashTable *by_key = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    /* Собираем новые записи и добавляем в модель одним splice(): иначе каждый
     * append дёргает GtkSortListModel и перепривязку вьюх (с загрузкой обложек)
     * заново, что даёт квадратичную сложность на больших медиатеках. */
    GPtrArray *new_items = g_ptr_array_new_with_free_func(g_object_unref);

    for (guint i = 0; i < av->tracks->len; i++) {
        Track *t = g_ptr_array_index(av->tracks, i);
        /* Синглы (треки без альбома) — отдельный раздел «Треки», в альбомах их нет. */
        if (track_is_single(t)) continue;
        if (av->liked_only && !favorites_album_is_liked(t->album, t->album_artist)) {
            continue;
        }

        char *key = g_strdup_printf("%s\x1f%s",
                                    t->album ? t->album : "",
                                    t->album_artist ? t->album_artist : "");

        AlbumItem *item = g_hash_table_lookup(by_key, key);
        if (!item) {
            item = album_item_new(t->album, t->album_artist, t->date, t->cover_path);
            g_hash_table_insert(by_key, key, item);
            g_ptr_array_add(new_items, item);
        } else {
            /* Дозаполняем недостающие метаданные из других треков альбома. */
            if ((!item->cover_path || !*item->cover_path) && t->cover_path && *t->cover_path) {
                g_free(item->cover_path);
                item->cover_path = g_strdup(t->cover_path);
            }
            if ((!item->date || !*item->date) && t->date && *t->date) {
                g_free(item->date);
                item->date = g_strdup(t->date);
            }
            g_free(key);
        }
    }

    if (new_items->len > 0) {
        g_list_store_splice(av->store, 0, 0, new_items->pdata, new_items->len);
    }
    g_ptr_array_unref(new_items);
    g_hash_table_destroy(by_key);

    /* Шапка раздела показывает число альбомов. */
    ui_content_header_set_count(av->title_widget,
        av->liked_only ? _("Любимые альбомы") : _("Альбомы"),
        g_list_model_get_n_items(G_LIST_MODEL(av->store)));
}

static void on_favorites_changed(gpointer user_data) {
    TabAlbums *av = user_data;
    if (av->liked_only) rebuild_store(av);
}

/* Контекстное меню карточки альбома (правый клик / долгое нажатие). Массив
 * треков живёт вместе с popover — его используют действия меню. */
static GtkWidget *make_album_menu(GObject *item, gpointer user_data) {
    TabAlbums *av = user_data;
    AlbumItem *al = MC_ALBUM_ITEM(item);
    GPtrArray *tracks = ui_collect_album_tracks(av->tracks, al->album, al->artist);
    GtkWidget *popover = album_menu_popover_new(av->player, tracks, al->album, al->artist);
    g_object_set_data_full(G_OBJECT(popover), "menu-tracks", tracks,
                           (GDestroyNotify)g_ptr_array_unref);
    return popover;
}

TabAlbums *tab_albums_new(Player *player, AdwOverlaySplitView *split_view, gboolean liked_only) {
    TabAlbums *av = g_new0(TabAlbums, 1);
    av->player = player;
    av->liked_only = liked_only;
    av->store = g_list_store_new(TYPE_ALBUM_ITEM);
    av->controls = menu_viewcontrols_new(TRUE, on_controls_changed, av);

    MediaBrowserConfig cfg = {
        .title_col_name    = _("Альбом"),
        .subtitle_col_name = _("Исполнитель"),
        .date_col_name     = _("Год"),
        .get_title         = get_item_album,
        .get_subtitle      = get_item_artist,
        .get_cover_path    = get_item_cover,
        .get_date          = get_item_date,
        .make_menu         = make_album_menu,
        .empty_icon        = "media-optical-symbolic",
        .empty_title       = liked_only ? _("Нет любимых альбомов") : _("Нет альбомов"),
        .empty_description = _("Добавьте музыку в папку «Музыка» или обновите медиатеку."),
    };

    av->browser = media_browser_new(av->store, av->controls, &cfg, on_album_activated, av);

    GtkWidget *hb = ui_create_content_header(split_view);
    av->title_widget = ui_content_header_title(hb, liked_only ? _("Любимые альбомы")
                                                              : _("Альбомы"));
    adw_header_bar_pack_end(ADW_HEADER_BAR(hb), menu_viewcontrols_get_widget(av->controls));

    AdwToolbarView *tv = ADW_TOOLBAR_VIEW(adw_toolbar_view_new());
    gtk_widget_add_css_class(GTK_WIDGET(tv), "view");
    adw_toolbar_view_set_top_bar_style(tv, ADW_TOOLBAR_FLAT);
    adw_toolbar_view_add_top_bar(tv, hb);
    adw_toolbar_view_set_content(tv, media_browser_get_widget(av->browser));

    AdwNavigationPage *root = adw_navigation_page_new(
        GTK_WIDGET(tv), liked_only ? _("Любимые альбомы") : _("Альбомы"));
    av->nav = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
    av->root = root;
    adw_navigation_view_add(av->nav, root);

    /* В разделе «Любимые» лайк с любой карточки должен перестроить список. */
    if (liked_only) favorites_add_listener(on_favorites_changed, av);

    return av;
}

GtkWidget *tab_albums_get_widget(TabAlbums *av) {
    return GTK_WIDGET(av->nav);
}

MenuViewcontrols *tab_albums_get_controls(TabAlbums *av) {
    return av->controls;
}

void tab_albums_set_tracks(TabAlbums *av, GPtrArray *tracks) {
    if (av->tracks) g_ptr_array_unref(av->tracks);
    av->tracks = tracks ? g_ptr_array_ref(tracks) : NULL;
    rebuild_store(av);
}

void tab_albums_refresh_playing(TabAlbums *av, const char *playing_uri) {
    ui_highlight_playing_in_list(av->active_sublist, playing_uri);
}

void tab_albums_open_album(TabAlbums *av, const char *album, const char *album_artist) {
    if (!av || !av->tracks || !album) return;

    /* Возвращаемся к списку, чтобы меню не плодило вложенные страницы. */
    if (av->root) {
        adw_navigation_view_pop_to_page(av->nav, av->root);
    }
    push_album_page(av, album, album_artist);
}

void tab_albums_open_artist(TabAlbums *av, const char *artist) {
    if (!av || !av->tracks) return;
    view_artist_details_open(av->nav, av->player, av->tracks, artist,
                            on_open_album_for_artist, av);
}

void tab_albums_free(TabAlbums *av) {
    if (!av) return;
    tab_albums_set_active_sublist(av, NULL);
    favorites_remove_listener(on_favorites_changed, av);
    if (av->tracks) g_ptr_array_unref(av->tracks);
    media_browser_free(av->browser);
    menu_viewcontrols_free(av->controls);
    if (av->store) g_object_unref(av->store);
    g_free(av);
}

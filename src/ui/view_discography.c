#include "view_discography.h"
#include "track.h"
#include "menu_track.h"
#include "ui_helpers.h"

#include <glib/gi18n.h>
#include <string.h>

/* Обложка альбома в списке релизов. */
#define VIEW_DISCOGRAPHY_ALBUM_COVER 120
/* Обложка сингла в списке релизов. */
#define VIEW_DISCOGRAPHY_SINGLE_COVER 40

/* ===== вспомогательное форматирование ===== */

/* Подставляет число в уже выбранную форму существительного: форму даёт
 * ngettext() в точке вызова, чтобы xgettext видел обе строки (единственное и
 * множественное) и переводы содержали правильные числовые формы. */
static char *format_amount(guint n, const char *fmt) {
    return g_strdup_printf(fmt, n);
}

/* Суммарная длительность альбома парой крупнейших единиц: «X дней, Y часов»,
 * «X часов, Y минут», «X минут, Y секунд» или «X секунд» — так же, как на
 * странице альбома. Возвращает новую строку (g_free). */
static char *format_total_duration(guint seconds) {
    guint days  = seconds / 86400;
    guint hours = (seconds % 86400) / 3600;
    guint mins  = (seconds % 3600) / 60;
    guint secs  = seconds % 60;

    if (days > 0) {
        char *d = format_amount(days, ngettext("%u день", "%u дней", days));
        char *h = format_amount(hours, ngettext("%u час", "%u часов", hours));
        char *out = g_strdup_printf("%s, %s", d, h);
        g_free(d);
        g_free(h);
        return out;
    }
    if (hours > 0) {
        char *h = format_amount(hours, ngettext("%u час", "%u часов", hours));
        char *m = format_amount(mins, ngettext("%u минута", "%u минут", mins));
        char *out = g_strdup_printf("%s, %s", h, m);
        g_free(h);
        g_free(m);
        return out;
    }
    if (mins > 0) {
        char *m = format_amount(mins, ngettext("%u минута", "%u минут", mins));
        char *s = format_amount(secs, ngettext("%u секунда", "%u секунд", secs));
        char *out = g_strdup_printf("%s, %s", m, s);
        g_free(m);
        g_free(s);
        return out;
    }
    return format_amount(secs, ngettext("%u секунда", "%u секунд", secs));
}

/* ===== описание альбома ===== */

void view_discography_album_entry_free(gpointer data) {
    ViewDiscographyAlbumEntry *e = data;
    if (!e) return;
    g_free(e->album);
    g_free(e->album_artist);
    g_free(e->cover);
    g_free(e->date);
    if (e->tracks) g_ptr_array_unref(e->tracks);
    g_free(e);
}

/* EP — альбом, название которого начинается с «EP » или заканчивается на « EP». */
static gboolean album_name_is_ep(const char *album) {
    if (!album || !*album) return FALSE;
    return g_str_has_prefix(album, "EP ") || g_str_has_suffix(album, " EP");
}

/* Сравнение дат релиза: пустая дата всегда в конце, направление задаётся desc
 * (TRUE — сначала новые). */
static int date_cmp_entries(const char *a, const char *b, gboolean desc) {
    gboolean ea = !(a && *a), eb = !(b && *b);
    if (ea || eb) {
        if (ea && eb) return 0;
        return ea ? 1 : -1;
    }
    int c = track_date_compare(a, b);
    return desc ? -c : c;
}

/* Группирует треки в альбомы по паре (название, album_artist), дозаполняя
 * обложку, дату и год из треков. Возвращает GPtrArray<ViewDiscographyAlbumEntry*>. */
GPtrArray *view_discography_collect_albums(GPtrArray *tracks, const char *artist) {
    GPtrArray *out = g_ptr_array_new_with_free_func(view_discography_album_entry_free);
    GHashTable *by_key = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);

    for (guint i = 0; i < tracks->len; i++) {
        Track *t = g_ptr_array_index(tracks, i);
        if (track_is_single(t)) continue;
        if (artist && !track_tag_has_artist(t->album_artist, artist)) continue;

        char *key = g_strdup_printf("%s\x1f%s",
                                    t->album ? t->album : "",
                                    t->album_artist ? t->album_artist : "");
        ViewDiscographyAlbumEntry *e = g_hash_table_lookup(by_key, key);
        if (!e) {
            e = g_new0(ViewDiscographyAlbumEntry, 1);
            e->album = g_strdup(t->album);
            e->album_artist = g_strdup(t->album_artist);
            e->cover = g_strdup(t->cover_path);
            e->tracks = g_ptr_array_new();
            e->is_ep = album_name_is_ep(t->album);
            g_hash_table_insert(by_key, key, e);
            g_ptr_array_add(out, e);
        } else {
            g_free(key);
        }

        e->track_count++;
        e->total_duration += t->duration;
        g_ptr_array_add(e->tracks, t);
        if ((!e->cover || !*e->cover) && t->cover_path && *t->cover_path) {
            g_free(e->cover);
            e->cover = g_strdup(t->cover_path);
        }
        if (t->date && *t->date &&
            (!e->date || track_date_compare(t->date, e->date) > 0)) {
            g_free(e->date);
            e->date = g_strdup(t->date);
        }
        if (e->year == 0 && t->year > 0) e->year = t->year;
        if (t->added > e->added) e->added = t->added;
    }
    g_hash_table_destroy(by_key);

    /* Треки внутри альбома — по номеру: так корректно работает «играть альбом». */
    for (guint i = 0; i < out->len; i++) {
        ViewDiscographyAlbumEntry *e = g_ptr_array_index(out, i);
        g_ptr_array_sort(e->tracks, ui_compare_tracks_by_number);
    }
    return out;
}

gint view_discography_compare_album_date(gconstpointer a, gconstpointer b, gpointer user_data) {
    const ViewDiscographyAlbumEntry *x = *(const ViewDiscographyAlbumEntry * const *)a;
    const ViewDiscographyAlbumEntry *y = *(const ViewDiscographyAlbumEntry * const *)b;
    return date_cmp_entries(x->date, y->date, GPOINTER_TO_INT(user_data));
}

/* ===== компактная строка альбома для полок ===== */

void view_discography_album_row_activated(GtkListBox *box, GtkListBoxRow *row, gpointer user_data) {
    (void)box;
    (void)user_data;
    const char *album = g_object_get_data(G_OBJECT(row), "album");
    const char *album_artist = g_object_get_data(G_OBJECT(row), "album-artist");
    ViewDiscographyOpenAlbumFn fn = g_object_get_data(G_OBJECT(row), "open-fn");
    gpointer data = g_object_get_data(G_OBJECT(row), "open-data");
    if (fn && album && *album) fn(album, album_artist, data);
}

GtkWidget *view_discography_album_entry_row(const ViewDiscographyAlbumEntry *e) {
    AdwActionRow *row = ADW_ACTION_ROW(adw_action_row_new());
    adw_preferences_row_set_use_markup(ADW_PREFERENCES_ROW(row), FALSE);
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row),
                                  e->album ? track_display_album(e->album) : _("Без названия"));
    adw_action_row_set_title_lines(row, 2);

    if (e->cover && *e->cover) {
        GtkWidget *cover = ui_create_fixed_size_bin(
            ui_create_cover_widget(e->cover, VIEW_DISCOGRAPHY_ALBUM_COVER), VIEW_DISCOGRAPHY_ALBUM_COVER);
        adw_action_row_add_prefix(row, cover);
    }

    char *date = track_date_display(e->date);
    GString *sub = g_string_new(NULL);
    if (e->album_artist && *e->album_artist) g_string_append(sub, e->album_artist);
    if (date) {
        if (sub->len) g_string_append(sub, " · ");
        g_string_append(sub, date);
    }
    if (e->total_duration > 0) {
        char *dur = format_total_duration(e->total_duration);
        if (sub->len) g_string_append(sub, " · ");
        g_string_append(sub, dur);
        g_free(dur);
    }
    g_free(date);
    adw_action_row_set_subtitle(row, sub->str);
    adw_action_row_set_subtitle_lines(row, 1);
    g_string_free(sub, TRUE);

    GtkWidget *chevron = gtk_image_new_from_icon_name("go-next-symbolic");
    gtk_widget_add_css_class(chevron, "dim-label");
    adw_action_row_add_suffix(row, chevron);

    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), TRUE);
    g_object_set_data_full(G_OBJECT(row), "album", g_strdup(e->album ? e->album : ""), g_free);
    g_object_set_data_full(G_OBJECT(row), "album-artist",
                           g_strdup(e->album_artist ? e->album_artist : ""), g_free);
    return GTK_WIDGET(row);
}

/* ===== виртуализированный список релизов =====
 * Раньше на каждый трек медиатеки строился отдельный виджет-строка (и это
 * дублировалось во всех вкладках релизов) — сотни мегабайт на большой
 * медиатеке. Теперь список — плоская модель в GtkListView: строки создаются
 * только для видимых элементов, а порядок «альбом → треки» задаётся
 * последовательностью элементов модели. */

/* Фильтр списка: что показывать. */
typedef enum {
    DISCOG_FILTER_ALL = 0,
    DISCOG_FILTER_ALBUMS,  /* альбомы, кроме EP */
    DISCOG_FILTER_EP,
    DISCOG_FILTER_SINGLES,
} ViewDiscographyFilter;

/* Элемент объединённого списка релизов (до сортировки): альбом либо сингл. */
typedef struct {
    gboolean is_album;
    ViewDiscographyAlbumEntry *album; /* заимствован */
    Track *track;      /* заимствован */
} ViewDiscographyItem;

/* ===== элементы плоской модели списка ===== */

typedef enum {
    DISCOG_ITEM_ALBUM_HEADER,   /* строка-заголовок альбома */
    DISCOG_ITEM_TRACK,          /* строка трека (или сингла) */
    DISCOG_ITEM_DISC_SEPARATOR, /* подпись «Диск N» перед первым треком диска */
} DiscogItemKind;

#define DISCOG_ITEM_TYPE (discog_item_get_type())
G_DECLARE_FINAL_TYPE(DiscogItem, discog_item, TUNES, DISCOG_ITEM, GObject)

struct _DiscogItem {
    GObject parent_instance;
    DiscogItemKind kind;
    ViewDiscographyAlbumEntry *album; /* header: заимствован */
    Track *track;                     /* track: заимствован */
    guint flat_index;                 /* track: индекс в очереди запуска */
    guint disc_number;                /* separator */
    const char *disc_subtitle;        /* separator: заимствован */
    gboolean group_first;             /* первый элемент карточки (скругление сверху) */
    gboolean group_last;              /* последний элемент карточки (скругление снизу) */
    gboolean playing;                 /* для подсветки играющего трека */
};

enum {
    DISCOG_ITEM_PROP_0,
    DISCOG_ITEM_PROP_PLAYING,
    DISCOG_ITEM_N_PROPS
};
static GParamSpec *discog_item_props[DISCOG_ITEM_N_PROPS];

G_DEFINE_FINAL_TYPE(DiscogItem, discog_item, G_TYPE_OBJECT)

static void discog_item_set_property(GObject *obj, guint prop_id,
                                     const GValue *value, GParamSpec *pspec) {
    DiscogItem *self = TUNES_DISCOG_ITEM(obj);
    switch (prop_id) {
        case DISCOG_ITEM_PROP_PLAYING: self->playing = g_value_get_boolean(value); break;
        default: G_OBJECT_WARN_INVALID_PROPERTY_ID(obj, prop_id, pspec);
    }
}

static void discog_item_get_property(GObject *obj, guint prop_id,
                                     GValue *value, GParamSpec *pspec) {
    DiscogItem *self = TUNES_DISCOG_ITEM(obj);
    switch (prop_id) {
        case DISCOG_ITEM_PROP_PLAYING: g_value_set_boolean(value, self->playing); break;
        default: G_OBJECT_WARN_INVALID_PROPERTY_ID(obj, prop_id, pspec);
    }
}

static void discog_item_class_init(DiscogItemClass *klass) {
    GObjectClass *oc = G_OBJECT_CLASS(klass);
    oc->set_property = discog_item_set_property;
    oc->get_property = discog_item_get_property;

    discog_item_props[DISCOG_ITEM_PROP_PLAYING] =
        g_param_spec_boolean("playing", NULL, NULL, FALSE,
                             G_PARAM_READWRITE | G_PARAM_STATIC_NAME);
    g_object_class_install_properties(oc, DISCOG_ITEM_N_PROPS, discog_item_props);
}

static void discog_item_init(DiscogItem *self) {
    (void)self;
}

static DiscogItem *discog_item_new(DiscogItemKind kind) {
    DiscogItem *item = g_object_new(DISCOG_ITEM_TYPE, NULL);
    item->kind = kind;
    return item;
}

struct _ViewDiscography {
    Player *player;
    ViewDiscographySortMode sort_mode;
    ViewDiscographyOpenAlbumFn on_open_album;
    gpointer on_open_data;

    GPtrArray *albums;  /* ViewDiscographyAlbumEntry* (владеет ссылкой) */
    GPtrArray *singles; /* Track* (владеет ссылкой на массив) */
    char *artist;

    GtkWidget *widget;   /* прокручиваемое содержимое (внешний виджет страницы) */
    GtkWidget *scrolled; /* область прокрутки списка (скрывается при пустом списке) */
    GtkWidget *empty_lbl;

    GtkWidget *controls;        /* фильтр-дропдаун + переключатель сортировки */
    GtkWidget *filter_dropdown; /* GtkDropDown: тип релиза */

    GtkListView *view;   /* виртуализированный список */
    GListStore *store;   /* DiscogItem* (владеет ссылкой) */
    GPtrArray *flat;     /* Track* в порядке показа: очередь для «играть всё» */

    ViewDiscographyFilter filter;
    gboolean desc;
};

static void view_discography_rebuild(ViewDiscography *dv);

/* ===== разделитель диска ===== */

/* Разделитель перед группой треков одного диска (как на странице альбома). Это
 * не строка списка, поэтому разделитель читается как подпись секции. */
static GtkWidget *create_discography_disc_separator(guint disc, const char *subtitle) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(box, "discog-card");
    gtk_widget_add_css_class(box, "discog-sep");

    char *text = (subtitle && *subtitle)
        ? g_strdup_printf(_("Диск %u · %s"), disc > 0 ? disc : 1, subtitle)
        : g_strdup_printf(_("Диск %u"), disc > 0 ? disc : 1);
    GtkWidget *lbl = gtk_label_new(text);
    g_free(text);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
    gtk_widget_add_css_class(lbl, "dim-label");
    gtk_widget_add_css_class(lbl, "caption-heading");
    gtk_box_append(GTK_BOX(box), lbl);
    return box;
}

/* ===== оформление карточек =====
 * В плоском списке карточку релиза (раньше — отдельный GtkListBox с классом
 * .boxed-list) собираем из карточки-строки (.discog-card), вложенной в строку
 * GtkListView: фон даёт .discog-card, скругление углов — .discog-first /
 * .discog-last, а отступ между карточками — margin-top у clamp первой строки
 * карточки (см. discog_bind). */
static void ensure_discog_css(void) {
    static gboolean loaded = FALSE;
    if (loaded) return;
    loaded = TRUE;

    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_string(css,
        /* Фон и подсветку наведения/нажатия рисуем на самой карточке
         * (.discog-host на .discog-card), ограниченной по ширине и
         * отцентрованной внутри строки. Сама строка GtkListView растянута на
         * всю ширину, чтобы полоса прокрутки уходила к краю окна.
         * Скругление внешних углов — .discog-first/.discog-last. Переход по
         * цвету делает подсветку плавной. */
        ".discog-host {"
        "  background-color: @card_bg_color;"
        /* Лёгкая тень карточки, как у .boxed-list на странице альбома. Группа
         * релиза — это несколько строк GtkListView, поэтому тень собираем по
         * строкам: боковые части на всех строках, верхнюю — только на первой,
         * нижнюю — только на последней.
         * У всех размытых теней spread по модулю больше blur, поэтому тень не
         * выходит за пределы своей строки и не залезает на разделители соседних
         * строк (смещение даёт нужный боковой/нижний выступ). */
        "  box-shadow:"
        "    1px 0 0 RGB(0 0 6 / 3%),"
        "    -1px 0 0 RGB(0 0 6 / 3%),"
        "    5px 0 4px -5px RGB(0 0 6 / 7%),"
        "    -5px 0 4px -5px RGB(0 0 6 / 7%),"
        "    10px 0 9px -10px RGB(0 0 6 / 4%),"
        "    -10px 0 9px -10px RGB(0 0 6 / 4%);"
        "  transition-property: background-color;"
        "  transition-duration: 150ms;"
        "  transition-timing-function: ease;"
        "}"
        ".discog-host:hover { background-color: mix(@card_bg_color, @window_fg_color, 0.03); }"
        ".discog-host:active { background-color: mix(@card_bg_color, @window_fg_color, 0.06); }"
        /* Строку-разделитель «Диск N» не подсвечиваем при наведении/нажатии. */
        ".discog-sep-host:hover,"
        ".discog-sep-host:active { background-color: @card_bg_color; }"
        /* Играющий трек подсвечивается акцентным цветом текста (класс accent,
         * как на странице альбома), без заливки фона. */
        /* Разделитель между строками внутри карточки — тонкая 1px-линия, как у
         * .boxed-list на странице альбома. Adwaita по умолчанию даёт строкам
         * listview отступ 2px, из-за которого между карточками треков возникал
         * «толстый» зазор: обнуляем его, чтобы фоны карточек сомкнулись, а
         * разделитель рисовала граница. */
        ".discog-scroll listview > row { padding: 0; }"
        ".discog-host:not(.discog-last) { border-bottom: 1px solid @card_shade_color; }"
        ".discog-host.discog-first {"
        "  border-top-left-radius: 12px;"
        "  border-top-right-radius: 12px;"
        "  box-shadow:"
        "    1px 0 0 RGB(0 0 6 / 3%),"
        "    -1px 0 0 RGB(0 0 6 / 3%),"
        "    0 -1px 0 RGB(0 0 6 / 3%),"
        "    5px 0 4px -5px RGB(0 0 6 / 7%),"
        "    -5px 0 4px -5px RGB(0 0 6 / 7%),"
        "    10px 0 9px -10px RGB(0 0 6 / 4%),"
        "    -10px 0 9px -10px RGB(0 0 6 / 4%);"
        "}"
        ".discog-host.discog-last {"
        "  border-bottom-left-radius: 12px;"
        "  border-bottom-right-radius: 12px;"
        "  box-shadow:"
        "    1px 0 0 RGB(0 0 6 / 3%),"
        "    -1px 0 0 RGB(0 0 6 / 3%),"
        "    0 1px 0 RGB(0 0 6 / 3%),"
        "    5px 0 4px -5px RGB(0 0 6 / 7%),"
        "    -5px 0 4px -5px RGB(0 0 6 / 7%),"
        "    10px 0 9px -10px RGB(0 0 6 / 4%),"
        "    -10px 0 9px -10px RGB(0 0 6 / 4%),"
        "    0 6px 5px -6px RGB(0 0 6 / 7%),"
        "    0 11px 9px -11px RGB(0 0 6 / 4%);"
        "}"
        /* Одиночная карточка (сингл): верхняя и нижняя части сразу. */
        ".discog-host.discog-first.discog-last {"
        "  box-shadow:"
        "    1px 0 0 RGB(0 0 6 / 3%),"
        "    -1px 0 0 RGB(0 0 6 / 3%),"
        "    0 -1px 0 RGB(0 0 6 / 3%),"
        "    0 1px 0 RGB(0 0 6 / 3%),"
        "    5px 0 4px -5px RGB(0 0 6 / 7%),"
        "    -5px 0 4px -5px RGB(0 0 6 / 7%),"
        "    10px 0 9px -10px RGB(0 0 6 / 4%),"
        "    -10px 0 9px -10px RGB(0 0 6 / 4%),"
        "    0 6px 5px -6px RGB(0 0 6 / 7%),"
        "    0 11px 9px -11px RGB(0 0 6 / 4%);"
        "}"
        ".discog-card { padding: 8px 12px; }"
        /* Фон области прокрутки делаем прозрачным, чтобы он совпадал с фоном
         * страницы (как в очереди, см. view_queue.c). Явный background-color
         * обязателен: у GtkListView (класс .view) свой фон view_bg, из-за
         * которого полупрозрачные карточки выглядели бы темнее. */
        ".discog-scroll,"
        ".discog-scroll viewport,"
        ".discog-scroll listview {"
        "  background-color: transparent;"
        "  background-image: none;"
        "}");
    gtk_style_context_add_provider_for_display(gdk_display_get_default(),
                                               GTK_STYLE_PROVIDER(css),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);
}

/* ===== построение строк ===== */

/* Клик по карточке (а не по всей ширине строки) запускает трек/открывает
 * альбом. Строка списка не активна (см. discog_setup), поэтому клики вне
 * карточки ничего не делают, а подсветка наведения живёт только на карточке. */
static void on_discog_card_clicked(GtkGestureClick *gesture, int n_press, double x, double y,
                                   gpointer user_data) {
    (void)n_press; (void)x; (void)y; (void)user_data;
    GtkWidget *card = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture));
    ViewDiscography *dv = g_object_get_data(G_OBJECT(card), "discog-view");
    DiscogItem *item = g_object_get_data(G_OBJECT(card), "discog-item");
    if (!dv || !item) return;

    if (item->kind == DISCOG_ITEM_TRACK && item->track) {
        if (dv->flat && item->flat_index < dv->flat->len) {
            player_set_queue_and_play(dv->player, dv->flat, (int)item->flat_index);
        }
    } else if (item->kind == DISCOG_ITEM_ALBUM_HEADER && item->album &&
               dv->on_open_album && item->album->album && *item->album->album) {
        dv->on_open_album(item->album->album, item->album->album_artist, dv->on_open_data);
    }
}

/* Клик только по самой карточке: строка растянута на всю ширину ради полосы
 * прокрутки у края окна, поэтому активацию вешаем на содержимое строки. */
static void discog_card_add_click(GtkWidget *card) {
    GtkGesture *click = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(click), GDK_BUTTON_PRIMARY);
    g_signal_connect(click, "released", G_CALLBACK(on_discog_card_clicked), NULL);
    gtk_widget_add_controller(card, GTK_EVENT_CONTROLLER(click));
}

/* Заголовок альбома: обложка, название, подпись и шеврон. Клик открывает альбом. */
static GtkWidget *build_album_header_row(void) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_add_css_class(box, "discog-card");

    GtkWidget *cover_slot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_valign(cover_slot, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(box), cover_slot);

    GtkWidget *meta = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_valign(meta, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(meta, TRUE);

    GtkWidget *title = gtk_label_new(NULL);
    gtk_label_set_xalign(GTK_LABEL(title), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(title), PANGO_ELLIPSIZE_END);
    gtk_widget_add_css_class(title, "title-4");
    gtk_box_append(GTK_BOX(meta), title);

    GtkWidget *sub = gtk_label_new(NULL);
    gtk_label_set_xalign(GTK_LABEL(sub), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(sub), PANGO_ELLIPSIZE_END);
    gtk_widget_add_css_class(sub, "dim-label");
    gtk_widget_add_css_class(sub, "caption");
    gtk_box_append(GTK_BOX(meta), sub);
    gtk_box_append(GTK_BOX(box), meta);

    GtkWidget *chevron = gtk_image_new_from_icon_name("go-next-symbolic");
    gtk_widget_add_css_class(chevron, "dim-label");
    gtk_widget_set_valign(chevron, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(box), chevron);

    g_object_set_data(G_OBJECT(box), "cover-slot", cover_slot);
    g_object_set_data(G_OBJECT(box), "title-label", title);
    g_object_set_data(G_OBJECT(box), "sub-label", sub);
    discog_card_add_click(box);
    return box;
}

/* Строка трека: обычный GtkBox (AdwActionRow в GtkListView использовать нельзя).
 * Префикс — обложка сингла или номер трека, справа — длительность и меню/сердечко.
 * Клик запускает список с этого трека. */
static GtkWidget *build_track_row(ViewDiscography *dv) {
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_add_css_class(row, "discog-card");

    GtkWidget *prefix = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_set_valign(prefix, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(row), prefix);

    GtkWidget *text = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_valign(text, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(text, TRUE);

    GtkWidget *title = gtk_label_new(NULL);
    gtk_label_set_xalign(GTK_LABEL(title), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(title), PANGO_ELLIPSIZE_END);
    gtk_widget_set_hexpand(title, TRUE);
    gtk_box_append(GTK_BOX(text), title);

    GtkWidget *sub = gtk_label_new(NULL);
    gtk_label_set_xalign(GTK_LABEL(sub), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(sub), PANGO_ELLIPSIZE_END);
    gtk_widget_add_css_class(sub, "dim-label");
    gtk_widget_add_css_class(sub, "caption");
    gtk_widget_set_visible(sub, FALSE);
    gtk_box_append(GTK_BOX(text), sub);
    gtk_box_append(GTK_BOX(row), text);

    GtkWidget *suffix = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_valign(suffix, GTK_ALIGN_CENTER);

    GtkWidget *dur_lbl = gtk_label_new(NULL);
    gtk_label_set_xalign(GTK_LABEL(dur_lbl), 1.0);
    gtk_widget_add_css_class(dur_lbl, "dim-label");
    gtk_widget_add_css_class(dur_lbl, "numeric");
    gtk_box_append(GTK_BOX(suffix), dur_lbl);

    GtkWidget *actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_valign(actions, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(suffix), actions);
    gtk_box_append(GTK_BOX(row), suffix);

    /* Кнопки создаём один раз; на привязке подставляется только текущий трек. */
    menu_track_attach_row(row, actions, MENU_TRACK_CONTEXT_ARTIST, dv->player);

    g_object_set_data(G_OBJECT(row), "prefix-slot", prefix);
    g_object_set_data(G_OBJECT(row), "title-label", title);
    g_object_set_data(G_OBJECT(row), "sub-label", sub);
    g_object_set_data(G_OBJECT(row), "dur-label", dur_lbl);
    discog_card_add_click(row);
    return row;
}

/* Подсветка играющего трека: класс accent на карточке (акцентный цвет текста,
 * как на странице альбома) и анимированный эквалайзер в слоте префикса.
 * Эквалайзер рисуется текущим цветом, поэтому тоже получает акцент. */
static void track_row_set_playing(GtkWidget *card, gboolean playing) {
    if (playing) gtk_widget_add_css_class(card, "accent");
    else         gtk_widget_remove_css_class(card, "accent");

    GtkWidget *prefix = g_object_get_data(G_OBJECT(card), "prefix-slot");
    if (!prefix) return;
    GtkWidget *icon = g_object_get_data(G_OBJECT(card), "playing-icon");
    if (playing && !icon) {
        icon = ui_create_equalizer();
        gtk_widget_set_valign(icon, GTK_ALIGN_CENTER);
        gtk_box_prepend(GTK_BOX(prefix), icon);
        g_object_set_data(G_OBJECT(card), "playing-icon", icon);
    } else if (!playing && icon) {
        gtk_box_remove(GTK_BOX(prefix), icon);
        g_object_set_data(G_OBJECT(card), "playing-icon", NULL);
    }
}

/* Обновление подсветки играющего трека через свойство элемента ("playing"):
 * items-changed в GTK 4.12+ не вызывает повторный bind для того же элемента. */
static void on_item_playing_changed(GObject *obj, GParamSpec *pspec, gpointer user_data) {
    (void)pspec;
    track_row_set_playing(GTK_WIDGET(user_data), TUNES_DISCOG_ITEM(obj)->playing);
}

static void playing_handler_unbind(GtkWidget *row) {
    GObject *item = g_object_get_data(G_OBJECT(row), "playing-item");
    gulong id = (gulong)GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(row), "playing-handler"));
    if (item && id) g_signal_handler_disconnect(item, id);
    g_object_set_data(G_OBJECT(row), "playing-item", NULL);
    g_object_set_data(G_OBJECT(row), "playing-handler", NULL);
}

static void playing_handler_bind(GtkWidget *row, DiscogItem *item) {
    playing_handler_unbind(row);
    gulong id = g_signal_connect_object(G_OBJECT(item), "notify::playing",
                                        G_CALLBACK(on_item_playing_changed), row, 0);
    g_object_set_data(G_OBJECT(row), "playing-item", item);
    g_object_set_data(G_OBJECT(row), "playing-handler", GUINT_TO_POINTER((guint)id));
}

/* ===== наполнение строк данными ===== */

static void bind_album_header_row(GtkWidget *row, DiscogItem *item, ViewDiscography *dv) {
    (void)dv;
    ViewDiscographyAlbumEntry *e = item->album;

    GtkWidget *cover_slot = g_object_get_data(G_OBJECT(row), "cover-slot");
    GtkWidget *old = gtk_widget_get_first_child(cover_slot);
    if (old) { ui_detach_cover(old); gtk_box_remove(GTK_BOX(cover_slot), old); }
    if (e->cover && *e->cover) {
        gtk_box_append(GTK_BOX(cover_slot),
            ui_create_fixed_size_bin(ui_create_cover_widget(e->cover, VIEW_DISCOGRAPHY_ALBUM_COVER),
                                     VIEW_DISCOGRAPHY_ALBUM_COVER));
    }

    gtk_label_set_text(GTK_LABEL(g_object_get_data(G_OBJECT(row), "title-label")),
                       e->album ? track_display_album(e->album) : _("Без названия"));

    char *date = track_date_display(e->date);
    GString *sub = g_string_new(NULL);
    if (e->album_artist && *e->album_artist) g_string_append(sub, e->album_artist);
    if (date) {
        if (sub->len) g_string_append(sub, " · ");
        g_string_append(sub, date);
    }
    if (e->total_duration > 0) {
        char *dur = format_total_duration(e->total_duration);
        if (sub->len) g_string_append(sub, " · ");
        g_string_append(sub, dur);
        g_free(dur);
    }
    g_free(date);
    gtk_label_set_text(GTK_LABEL(g_object_get_data(G_OBJECT(row), "sub-label")), sub->str);
    g_string_free(sub, TRUE);
}

static void bind_track_row(GtkWidget *row, DiscogItem *item, ViewDiscography *dv) {
    Track *t = item->track;
    gtk_label_set_text(GTK_LABEL(g_object_get_data(G_OBJECT(row), "title-label")),
                       t->title ? t->title : _("Без названия"));

    GtkWidget *prefix = g_object_get_data(G_OBJECT(row), "prefix-slot");
    GtkWidget *old = gtk_widget_get_first_child(prefix);
    while (old) {
        GtkWidget *next = gtk_widget_get_next_sibling(old);
        ui_detach_cover(old);
        gtk_box_remove(GTK_BOX(prefix), old);
        old = next;
    }
    /* Эквалайзер из слота префикса удалён вместе с содержимым — сбрасываем ссылку. */
    g_object_set_data(G_OBJECT(row), "playing-icon", NULL);

    GtkWidget *sub_lbl = g_object_get_data(G_OBJECT(row), "sub-label");

    if (track_is_single(t)) {
        /* Сингл: обложка, а в подписи — исполнитель (только если отличается от
         * исполнителя дискографии) и дата выхода. */
        if (t->cover_path && *t->cover_path) {
            gtk_box_append(GTK_BOX(prefix),
                ui_create_fixed_size_bin(ui_create_cover_widget(t->cover_path, VIEW_DISCOGRAPHY_SINGLE_COVER),
                                         VIEW_DISCOGRAPHY_SINGLE_COVER));
        }
        char *date = track_date_display(t->date);
        GString *sub = g_string_new(NULL);
        if (t->artist && *t->artist && g_strcmp0(t->artist, dv->artist) != 0) {
            g_string_append(sub, t->artist);
        }
        if (date) {
            if (sub->len) g_string_append(sub, " · ");
            g_string_append(sub, date);
        }
        g_free(date);
        gtk_label_set_text(GTK_LABEL(sub_lbl), sub->str);
        gtk_widget_set_visible(sub_lbl, sub->len > 0);
        g_string_free(sub, TRUE);
    } else {
        /* Трек альбома: вместо обложки — номер трека, в подписи — исполнитель
         * трека, только если он отличается от исполнителя альбома. */
        char *num_str = (t->track_number > 0)
            ? g_strdup_printf("%u", t->track_number)
            : g_strdup("—");
        GtkWidget *num_lbl = gtk_label_new(num_str);
        g_free(num_str);
        gtk_widget_set_size_request(num_lbl, 28, -1);
        gtk_label_set_xalign(GTK_LABEL(num_lbl), 0.5);
        gtk_widget_add_css_class(num_lbl, "dim-label");
        gtk_widget_add_css_class(num_lbl, "numeric");
        gtk_box_append(GTK_BOX(prefix), num_lbl);

        gboolean show_artist = t->artist && t->album_artist &&
                               g_strcmp0(t->artist, t->album_artist) != 0;
        gtk_label_set_text(GTK_LABEL(sub_lbl), show_artist ? t->artist : "");
        gtk_widget_set_visible(sub_lbl, show_artist);
    }

    char *dur = ui_format_duration(t->duration);
    gtk_label_set_text(GTK_LABEL(g_object_get_data(G_OBJECT(row), "dur-label")), dur);
    g_free(dur);

    menu_track_row_set_track(row, t);
    track_row_set_playing(row, item->playing);
    playing_handler_bind(row, item);
}

/* ===== фабрика ячеек ===== */

static void discog_setup(GtkListItemFactory *factory, GtkListItem *li, gpointer user_data) {
    (void)factory; (void)user_data;
    gtk_list_item_set_child(li, NULL);
    /* Строку делаем неактивной: клик и подсветка должны работать только по
     * карточке, а не по всей ширине строки (см. discog_card_add_click). */
    gtk_list_item_set_activatable(li, FALSE);
    g_object_set_data(G_OBJECT(li), "built-kind", GINT_TO_POINTER(-1));
}

/* Строка GtkListView тянется на всю ширину области прокрутки — так полоса
 * прокрутки уходит к краю окна, — а карточка ограничена по ширине и
 * отцентрована через AdwClamp. Обёртка GtkBox нужна, чтобы верхний отступ
 * первой карточки (margin-top у clamp) отсчитывал контейнер строки. */
static GtkWidget *discog_wrap_row(GtkWidget *card) {
    GtkWidget *clamp = adw_clamp_new();
    adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 900);
    adw_clamp_set_tightening_threshold(ADW_CLAMP(clamp), 500);
    gtk_widget_set_margin_start(clamp, 16);
    gtk_widget_set_margin_end(clamp, 16);
    adw_clamp_set_child(ADW_CLAMP(clamp), card);

    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_append(GTK_BOX(row), clamp);
    return row;
}

/* Карточка — первый потомок clamp, clamp — первый потомок строки. */
static GtkWidget *discog_row_card(GtkWidget *row) {
    GtkWidget *clamp = row ? gtk_widget_get_first_child(row) : NULL;
    return clamp ? gtk_widget_get_first_child(clamp) : NULL;
}

/* Скругление внешних углов карточки в зависимости от места в группе релиза.
 * Оформление (фон, подсветка, скругление) вешаем на саму карточку, а не на
 * внутреннюю строку GtkListView: строка растянута на всю ширину ради полосы
 * прокрутки у края, поэтому фон не должен выходить за пределы карточки. */
static void discog_host_apply(GtkWidget *card, DiscogItem *item) {
    if (!card) return;
    gtk_widget_add_css_class(card, "discog-host");
    if (item->kind == DISCOG_ITEM_DISC_SEPARATOR) gtk_widget_add_css_class(card, "discog-sep-host");
    else                                          gtk_widget_remove_css_class(card, "discog-sep-host");
    if (item->group_first) gtk_widget_add_css_class(card, "discog-first");
    else                   gtk_widget_remove_css_class(card, "discog-first");
    if (item->group_last) gtk_widget_add_css_class(card, "discog-last");
    else                  gtk_widget_remove_css_class(card, "discog-last");
}

static void discog_bind(GtkListItemFactory *factory, GtkListItem *li, gpointer user_data) {
    (void)factory;
    ViewDiscography *dv = user_data;
    DiscogItem *item = TUNES_DISCOG_ITEM(gtk_list_item_get_item(li));
    int built = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(li), "built-kind"));

    /* Разделитель пересобираем на каждой привязке: его содержимое (номер диска)
     * зависит от элемента, а ячейки переиспользуются. */
    if (item->kind == DISCOG_ITEM_DISC_SEPARATOR) {
        gtk_list_item_set_child(li, NULL);
        GtkWidget *sep = create_discography_disc_separator(item->disc_number, item->disc_subtitle);
        gtk_list_item_set_child(li, discog_wrap_row(sep));
        g_object_set_data(G_OBJECT(li), "built-kind", GINT_TO_POINTER(-1));
        discog_host_apply(sep, item);
        return;
    }

    if (built != (int)item->kind) {
        gtk_list_item_set_child(li, NULL);
        GtkWidget *card = (item->kind == DISCOG_ITEM_ALBUM_HEADER)
            ? build_album_header_row()
            : build_track_row(dv);
        gtk_list_item_set_child(li, discog_wrap_row(card));
        g_object_set_data(G_OBJECT(li), "built-kind", GINT_TO_POINTER((int)item->kind));
    }

    GtkWidget *row = gtk_list_item_get_child(li);
    GtkWidget *clamp = gtk_widget_get_first_child(row);
    GtkWidget *card = gtk_widget_get_first_child(clamp);
    gtk_widget_set_margin_top(clamp, item->group_first ? 12 : 0);
    discog_host_apply(card, item);
    /* Обработчику клика нужны элемент и вид: запоминаем их на карточке. */
    g_object_set_data(G_OBJECT(card), "discog-view", dv);
    g_object_set_data(G_OBJECT(card), "discog-item", item);

    if (item->kind == DISCOG_ITEM_ALBUM_HEADER) {
        bind_album_header_row(card, item, dv);
    } else {
        bind_track_row(card, item, dv);
    }
}

static void discog_unbind(GtkListItemFactory *factory, GtkListItem *li, gpointer user_data) {
    (void)factory; (void)user_data;
    GtkWidget *card = discog_row_card(gtk_list_item_get_child(li));
    if (!card) return;

    /* Снимаем незавершённый запрос обложки и обнуляем трек меню: ячейка ушла с
     * экрана и будет переиспользована под другой элемент. */
    GtkWidget *slot = g_object_get_data(G_OBJECT(card), "cover-slot");
    if (!slot) slot = g_object_get_data(G_OBJECT(card), "prefix-slot");
    if (slot) {
        GtkWidget *cover = gtk_widget_get_first_child(slot);
        if (cover) ui_detach_cover(cover);
    }
    playing_handler_unbind(card);
    menu_track_row_set_track(card, NULL);
    g_object_set_data(G_OBJECT(card), "discog-item", NULL);
}

/* ===== сборка модели ===== */

/* Сравнение дат добавления: неизвестная (0) — в конце, desc — сначала новые. */
static int added_cmp(gint64 a, gint64 b, gboolean desc) {
    gboolean ea = (a == 0), eb = (b == 0);
    if (ea || eb) {
        if (ea && eb) return 0;
        return ea ? 1 : -1;
    }
    int c = (a < b) ? -1 : (a > b) ? 1 : 0;
    return desc ? -c : c;
}

static gint view_discography_compare_items(gconstpointer a, gconstpointer b, gpointer user_data) {
    ViewDiscography *dv = user_data;
    const ViewDiscographyItem *x = *(const ViewDiscographyItem * const *)a;
    const ViewDiscographyItem *y = *(const ViewDiscographyItem * const *)b;

    int c;
    if (dv->sort_mode == DISCOGRAPHY_SORT_ADDED) {
        gint64 ax = x->is_album ? x->album->added : x->track->added;
        gint64 ay = y->is_album ? y->album->added : y->track->added;
        c = added_cmp(ax, ay, dv->desc);
    } else {
        const char *dx = x->is_album ? x->album->date : x->track->date;
        const char *dy = y->is_album ? y->album->date : y->track->date;
        c = date_cmp_entries(dx, dy, dv->desc);
    }
    if (c != 0) return c;

    const char *nx = x->is_album ? x->album->album : x->track->title;
    const char *ny = y->is_album ? y->album->album : y->track->title;
    return g_utf8_collate(nx ? nx : "", ny ? ny : "");
}

static GPtrArray *view_discography_build_items(ViewDiscography *dv) {
    GPtrArray *items = g_ptr_array_new_with_free_func(g_free);
    ViewDiscographyFilter filter = dv->filter;

    if (filter == DISCOG_FILTER_ALL || filter == DISCOG_FILTER_ALBUMS ||
        filter == DISCOG_FILTER_EP) {
        for (guint i = 0; i < dv->albums->len; i++) {
            ViewDiscographyAlbumEntry *e = g_ptr_array_index(dv->albums, i);
            if (filter == DISCOG_FILTER_ALBUMS && e->is_ep) continue;
            if (filter == DISCOG_FILTER_EP && !e->is_ep) continue;
            ViewDiscographyItem *it = g_new0(ViewDiscographyItem, 1);
            it->is_album = TRUE;
            it->album = e;
            g_ptr_array_add(items, it);
        }
    }
    if (filter == DISCOG_FILTER_ALL || filter == DISCOG_FILTER_SINGLES) {
        for (guint i = 0; i < dv->singles->len; i++) {
            ViewDiscographyItem *it = g_new0(ViewDiscographyItem, 1);
            it->is_album = FALSE;
            it->track = g_ptr_array_index(dv->singles, i);
            g_ptr_array_add(items, it);
        }
    }

    if (items->len > 1) {
        g_ptr_array_sort_with_data(items, view_discography_compare_items, dv);
    }
    return items;
}

static void view_discography_rebuild(ViewDiscography *dv) {
    if (!dv->store) return;
    g_list_store_remove_all(dv->store);

    if (dv->flat) g_ptr_array_unref(dv->flat);
    dv->flat = g_ptr_array_new();

    Track *cur = player_get_current_track(dv->player);
    const char *playing_uri = cur ? cur->uri : NULL;

    GPtrArray *items = view_discography_build_items(dv);
    GPtrArray *new_items = g_ptr_array_new_with_free_func(g_object_unref);

    for (guint i = 0; i < items->len; i++) {
        ViewDiscographyItem *it = g_ptr_array_index(items, i);

        if (it->is_album) {
            ViewDiscographyAlbumEntry *e = it->album;

            DiscogItem *header = discog_item_new(DISCOG_ITEM_ALBUM_HEADER);
            header->album = e;
            header->group_first = TRUE;
            g_ptr_array_add(new_items, header);

            /* Номера/названия дисков показываем у многодисковых альбомов (или
             * когда у дисков есть подзаголовки) — как на странице альбома. */
            guint max_disc = 0;
            gboolean any_subtitle = FALSE;
            for (guint j = 0; j < e->tracks->len; j++) {
                Track *t = g_ptr_array_index(e->tracks, j);
                if (t->disc_number > max_disc) max_disc = t->disc_number;
                if (t->disc_subtitle && *t->disc_subtitle) any_subtitle = TRUE;
            }
            gboolean show_discs = max_disc > 1 || any_subtitle;

            int last_disc = -1;
            for (guint j = 0; j < e->tracks->len; j++) {
                Track *t = g_ptr_array_index(e->tracks, j);
                if (show_discs && (int)t->disc_number != last_disc) {
                    DiscogItem *sep = discog_item_new(DISCOG_ITEM_DISC_SEPARATOR);
                    sep->disc_number = t->disc_number;
                    sep->disc_subtitle = t->disc_subtitle;
                    g_ptr_array_add(new_items, sep);
                    last_disc = (int)t->disc_number;
                }
                DiscogItem *ti = discog_item_new(DISCOG_ITEM_TRACK);
                ti->track = t;
                ti->flat_index = dv->flat->len;
                ti->playing = playing_uri && t->uri && g_strcmp0(t->uri, playing_uri) == 0;
                g_ptr_array_add(dv->flat, t);
                g_ptr_array_add(new_items, ti);
            }
            /* Замыкаем карточку: последний добавленный элемент — последний трек. */
            DiscogItem *last = g_ptr_array_index(new_items, new_items->len - 1);
            last->group_last = TRUE;
        } else {
            DiscogItem *ti = discog_item_new(DISCOG_ITEM_TRACK);
            ti->track = it->track;
            ti->flat_index = dv->flat->len;
            ti->playing = playing_uri && it->track->uri &&
                          g_strcmp0(it->track->uri, playing_uri) == 0;
            ti->group_first = TRUE;
            ti->group_last = TRUE;
            g_ptr_array_add(dv->flat, it->track);
            g_ptr_array_add(new_items, ti);
        }
    }

    if (new_items->len > 0) {
        g_list_store_splice(dv->store, 0, 0, new_items->pdata, new_items->len);
    }
    g_ptr_array_unref(new_items);
    guint n = items->len;
    g_ptr_array_unref(items);

    gtk_widget_set_visible(dv->scrolled, n > 0);
    gtk_widget_set_visible(dv->empty_lbl, n == 0);
}

static void on_discography_filter_changed(GObject *dropdown, GParamSpec *pspec, gpointer user_data) {
    (void)pspec;
    ViewDiscography *dv = user_data;
    guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(dropdown));
    if (sel > DISCOG_FILTER_SINGLES) return;
    dv->filter = (ViewDiscographyFilter)sel;
    view_discography_rebuild(dv);
}

static void on_discography_sort_toggled(GtkToggleButton *btn, gpointer user_data) {
    ViewDiscography *dv = user_data;
    dv->desc = gtk_toggle_button_get_active(btn);
    gtk_image_set_from_icon_name(
        GTK_IMAGE(g_object_get_data(G_OBJECT(btn), "icon")),
        dv->desc ? "view-sort-descending-symbolic" : "view-sort-ascending-symbolic");
    gtk_widget_set_tooltip_text(GTK_WIDGET(btn),
                                dv->desc ? _("Сначала новые") : _("Сначала старые"));
    view_discography_rebuild(dv);
}

ViewDiscography *view_discography_new(Player *player, ViewDiscographySortMode sort_mode,
                                      ViewDiscographyOpenAlbumFn on_open_album,
                                      gpointer user_data) {
    ensure_discog_css();

    ViewDiscography *dv = g_new0(ViewDiscography, 1);
    dv->player = player;
    dv->sort_mode = sort_mode;
    dv->on_open_album = on_open_album;
    dv->on_open_data = user_data;
    dv->albums = g_ptr_array_new_with_free_func(view_discography_album_entry_free);
    dv->singles = g_ptr_array_new();
    dv->filter = DISCOG_FILTER_ALL;
    dv->desc = TRUE; /* по умолчанию сначала новые */

    /* Управление списком (тип релиза выпадающим списком + направление
     * сортировки) не входит в содержимое, а отдаётся наружу: вызывающий кладёт
     * его в шапку страницы (см. view_discography_get_controls). */
    GtkWidget *controls = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_valign(controls, GTK_ALIGN_CENTER);

    GtkStringList *type_items = gtk_string_list_new(NULL);
    gtk_string_list_append(type_items, _("Все"));
    gtk_string_list_append(type_items, _("Альбомы"));
    gtk_string_list_append(type_items, "EP");
    gtk_string_list_append(type_items, _("Синглы"));
    dv->filter_dropdown = gtk_drop_down_new(G_LIST_MODEL(type_items), NULL);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(dv->filter_dropdown), (guint)dv->filter);
    g_signal_connect(dv->filter_dropdown, "notify::selected",
                     G_CALLBACK(on_discography_filter_changed), dv);
    gtk_box_append(GTK_BOX(controls), dv->filter_dropdown);

    /* Переключатель направления сортировки по дате. */
    GtkWidget *sort_btn = gtk_toggle_button_new();
    GtkWidget *sort_icon = gtk_image_new_from_icon_name("view-sort-descending-symbolic");
    gtk_button_set_child(GTK_BUTTON(sort_btn), sort_icon);
    gtk_widget_add_css_class(sort_btn, "flat");
    gtk_widget_set_tooltip_text(sort_btn, _("Сначала новые"));
    g_object_set_data(G_OBJECT(sort_btn), "icon", sort_icon);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(sort_btn), TRUE);
    g_signal_connect(sort_btn, "toggled", G_CALLBACK(on_discography_sort_toggled), dv);
    gtk_box_append(GTK_BOX(controls), sort_btn);
    dv->controls = controls;

    /* Виртуализированный список: плоская модель + переиспользуемые ячейки.
     * Модель хранится в GListStore; ссылку держим и мы, и модель выбора. */
    dv->store = g_list_store_new(DISCOG_ITEM_TYPE);
    GtkListItemFactory *factory = gtk_signal_list_item_factory_new();
    g_signal_connect(factory, "setup", G_CALLBACK(discog_setup), NULL);
    g_signal_connect(factory, "bind", G_CALLBACK(discog_bind), dv);
    g_signal_connect(factory, "unbind", G_CALLBACK(discog_unbind), NULL);
    GtkNoSelection *sel = gtk_no_selection_new(G_LIST_MODEL(g_object_ref(dv->store)));
    dv->view = GTK_LIST_VIEW(gtk_list_view_new(GTK_SELECTION_MODEL(sel), factory));
    gtk_widget_add_css_class(GTK_WIDGET(dv->view), "discog-list");

    dv->empty_lbl = gtk_label_new(_("Нет релизов выбранного типа."));
    gtk_widget_add_css_class(dv->empty_lbl, "dim-label");
    gtk_widget_set_margin_top(dv->empty_lbl, 24);
    gtk_widget_set_halign(dv->empty_lbl, GTK_ALIGN_CENTER);
    gtk_widget_set_visible(dv->empty_lbl, FALSE);

    /* Область прокрутки вокруг списка: GtkListView виртуализирует строки только
     * когда сам получает ограниченную высоту, поэтому скроллер — его прямой
     * родитель. */
    dv->scrolled = gtk_scrolled_window_new();
    gtk_widget_add_css_class(dv->scrolled, "discog-scroll");
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(dv->scrolled),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(dv->scrolled), GTK_WIDGET(dv->view));
    gtk_widget_set_vexpand(dv->scrolled, TRUE);

    GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_vexpand(inner, TRUE);
    gtk_box_append(GTK_BOX(inner), dv->scrolled);
    gtk_box_append(GTK_BOX(inner), dv->empty_lbl);

    /* Область прокрутки занимает всю ширину страницы, поэтому полоса прокрутки
     * идёт по краю окна. Ширина карточек ограничивается и центрируется внутри
     * строк списка (см. discog_wrap_row). */
    dv->widget = inner;

    return dv;
}

GtkWidget *view_discography_get_controls(ViewDiscography *dv) {
    return dv->controls;
}

GtkWidget *view_discography_get_widget(ViewDiscography *dv) {
    return dv->widget;
}

void view_discography_set_entries(ViewDiscography *dv, GPtrArray *albums,
                                  GPtrArray *singles, const char *artist) {
    if (!dv) return;
    if (dv->albums) g_ptr_array_unref(dv->albums);
    dv->albums = albums ? g_ptr_array_ref(albums)
                        : g_ptr_array_new_with_free_func(view_discography_album_entry_free);
    if (dv->singles) g_ptr_array_unref(dv->singles);
    dv->singles = singles ? g_ptr_array_ref(singles) : g_ptr_array_new();
    g_free(dv->artist);
    dv->artist = g_strdup(artist);
    view_discography_rebuild(dv);
}

void view_discography_refresh_playing(ViewDiscography *dv, const char *playing_uri) {
    if (!dv || !dv->store) return;
    guint n = g_list_model_get_n_items(G_LIST_MODEL(dv->store));
    for (guint i = 0; i < n; i++) {
        GObject *obj = g_list_model_get_item(G_LIST_MODEL(dv->store), i);
        DiscogItem *item = TUNES_DISCOG_ITEM(obj);
        if (item->kind == DISCOG_ITEM_TRACK) {
            gboolean match = playing_uri && item->track && item->track->uri &&
                             g_strcmp0(item->track->uri, playing_uri) == 0;
            /* Уведомляем только при изменении: подсветку обновят привязанные ячейки. */
            if (item->playing != match) g_object_set(item, "playing", match, NULL);
        }
        g_object_unref(obj);
    }
}

guint view_discography_get_total(ViewDiscography *dv) {
    if (!dv) return 0;
    return dv->albums->len + dv->singles->len;
}

void view_discography_free(ViewDiscography *dv) {
    if (!dv) return;
    if (dv->albums) g_ptr_array_unref(dv->albums);
    if (dv->singles) g_ptr_array_unref(dv->singles);
    if (dv->flat) g_ptr_array_unref(dv->flat);
    if (dv->store) g_object_unref(dv->store);
    g_free(dv->artist);
    g_free(dv);
}

#include "ui_helpers.h"
#include "track.h"
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gdk/gdkkeysyms.h>
#include <glib/gi18n.h>

/* Сколько страниц (включая корневую) держим в стеке навигации раздела. */
#define UI_NAVIGATION_MAX_PAGES 4

/* ================= Контейнер, не задающий минимальную ширину =================
 * Обнуляет минимальную ширину ребёнка по горизонтали (натуральную сохраняет),
 * чтобы AdwBottomSheet не запрашивал больше ширины, чем есть в окне. Внутренние
 * AdwOverlaySplitView при этом сами ужимают боковые панели по доступному месту. */

/* Общий приём для всех обёрток, которые не должны задавать минимальную ширину. */
void ui_measure_min_width(GtkWidget *child, GtkOrientation orientation, int for_size,
                          int *minimum, int *natural,
                          int *minimum_baseline, int *natural_baseline) {
    if (child) {
        gtk_widget_measure(child, orientation, for_size,
                           minimum, natural, minimum_baseline, natural_baseline);
        if (orientation == GTK_ORIENTATION_HORIZONTAL && minimum) *minimum = 0;
    } else {
        if (minimum) *minimum = 0;
        if (natural) *natural = 0;
    }
}

#define TUNES_TYPE_MIN_WIDTH_BIN (tunes_min_width_bin_get_type())
G_DECLARE_FINAL_TYPE(TunesMinWidthBin, tunes_min_width_bin, TUNES, MIN_WIDTH_BIN, GtkWidget)

struct _TunesMinWidthBin {
    GtkWidget parent_instance;
    GtkWidget *child;
};

G_DEFINE_FINAL_TYPE(TunesMinWidthBin, tunes_min_width_bin, GTK_TYPE_WIDGET)

static void tunes_min_width_bin_measure(GtkWidget *widget, GtkOrientation orientation,
                                        int for_size, int *minimum, int *natural,
                                        int *minimum_baseline, int *natural_baseline) {
    TunesMinWidthBin *self = TUNES_MIN_WIDTH_BIN(widget);
    ui_measure_min_width(self->child, orientation, for_size,
                         minimum, natural, minimum_baseline, natural_baseline);
}

static void tunes_min_width_bin_allocate(GtkWidget *widget, int width, int height, int baseline) {
    TunesMinWidthBin *self = TUNES_MIN_WIDTH_BIN(widget);
    if (self->child) {
        gtk_widget_allocate(self->child, width, height, baseline, NULL);
    }
}

static void tunes_min_width_bin_dispose(GObject *object) {
    TunesMinWidthBin *self = TUNES_MIN_WIDTH_BIN(object);
    g_clear_pointer(&self->child, gtk_widget_unparent);
    G_OBJECT_CLASS(tunes_min_width_bin_parent_class)->dispose(object);
}

static void tunes_min_width_bin_class_init(TunesMinWidthBinClass *klass) {
    G_OBJECT_CLASS(klass)->dispose = tunes_min_width_bin_dispose;
}

static void tunes_min_width_bin_init(TunesMinWidthBin *self) {
    self->child = NULL;
    GtkLayoutManager *layout = gtk_custom_layout_new(NULL,
        tunes_min_width_bin_measure, tunes_min_width_bin_allocate);
    gtk_widget_set_layout_manager(GTK_WIDGET(self), layout);
}

GtkWidget *ui_create_min_width_bin(GtkWidget *child) {
    TunesMinWidthBin *bin = g_object_new(TUNES_TYPE_MIN_WIDTH_BIN, NULL);
    if (child) {
        bin->child = child;
        gtk_widget_set_parent(child, GTK_WIDGET(bin));
    }
    return GTK_WIDGET(bin);
}

/* ================= Контейнер фиксированного квадратного размера =================
 * Обложка (GtkFrame + GtkPicture) наследует натуральный размер декодированной
 * текстуры, поэтому в контейнере без жёстких размеров «квадрат» превращается в
 * прямоугольник, а круглый аватар — в овал. Эта обёртка сообщает ровно size×size
 * и выделяет ребёнку те же размеры. */
#define TUNES_TYPE_FIXED_SIZE_BIN (tunes_fixed_size_bin_get_type())
G_DECLARE_FINAL_TYPE(TunesFixedSizeBin, tunes_fixed_size_bin, TUNES, FIXED_SIZE_BIN, GtkWidget)

struct _TunesFixedSizeBin {
    GtkWidget parent_instance;
    GtkWidget *child;
    int size;
};

G_DEFINE_FINAL_TYPE(TunesFixedSizeBin, tunes_fixed_size_bin, GTK_TYPE_WIDGET)

static void tunes_fixed_size_bin_measure(GtkWidget *widget, GtkOrientation orientation,
                                            int for_size, int *minimum, int *natural,
                                            int *minimum_baseline, int *natural_baseline) {
    (void)orientation; (void)for_size;
    TunesFixedSizeBin *self = TUNES_FIXED_SIZE_BIN(widget);
    if (minimum) *minimum = self->size;
    if (natural) *natural = self->size;
    if (minimum_baseline) *minimum_baseline = -1;
    if (natural_baseline) *natural_baseline = -1;
}

static void tunes_fixed_size_bin_allocate(GtkWidget *widget, int width, int height, int baseline) {
    (void)width; (void)height;
    TunesFixedSizeBin *self = TUNES_FIXED_SIZE_BIN(widget);
    if (self->child) {
        gtk_widget_allocate(self->child, self->size, self->size, baseline, NULL);
    }
}

static void tunes_fixed_size_bin_dispose(GObject *object) {
    TunesFixedSizeBin *self = TUNES_FIXED_SIZE_BIN(object);
    g_clear_pointer(&self->child, gtk_widget_unparent);
    G_OBJECT_CLASS(tunes_fixed_size_bin_parent_class)->dispose(object);
}

static void tunes_fixed_size_bin_class_init(TunesFixedSizeBinClass *klass) {
    G_OBJECT_CLASS(klass)->dispose = tunes_fixed_size_bin_dispose;
}

static void tunes_fixed_size_bin_init(TunesFixedSizeBin *self) {
    self->child = NULL;
    self->size = 0;
    GtkLayoutManager *layout = gtk_custom_layout_new(NULL,
        tunes_fixed_size_bin_measure, tunes_fixed_size_bin_allocate);
    gtk_widget_set_layout_manager(GTK_WIDGET(self), layout);
}

GtkWidget *ui_create_fixed_size_bin(GtkWidget *child, int size) {
    TunesFixedSizeBin *bin = g_object_new(TUNES_TYPE_FIXED_SIZE_BIN, NULL);
    bin->size = size;
    gtk_widget_set_halign(GTK_WIDGET(bin), GTK_ALIGN_CENTER);
    gtk_widget_set_valign(GTK_WIDGET(bin), GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(GTK_WIDGET(bin), FALSE);
    gtk_widget_set_vexpand(GTK_WIDGET(bin), FALSE);
    if (child) {
        bin->child = child;
        gtk_widget_set_parent(child, GTK_WIDGET(bin));
    }
    return GTK_WIDGET(bin);
}

/* Стек навигации растёт при каждом переходе «альбом → исполнитель → альбом» и
 * не освобождает старые страницы до возврата к корню. Вытесняем самые давние
 * подстраницы через replace(): корень и несколько последних остаются, так что
 * «Назад» не пропадает, но память под бесконечную историю не копится. */
void ui_navigation_push_limited(AdwNavigationView *nav, AdwNavigationPage *page) {
    if (!nav || !page) return;

    GListModel *stack = adw_navigation_view_get_navigation_stack(nav);
    guint n = g_list_model_get_n_items(stack);
    if (n < UI_NAVIGATION_MAX_PAGES) {
        adw_navigation_view_push(nav, page);
        g_object_unref(stack);
        return;
    }

    /* Корень + (UI_NAVIGATION_MAX_PAGES - 2) самых свежих подстраниц + новая. */
    guint keep = UI_NAVIGATION_MAX_PAGES - 1;
    AdwNavigationPage **pages = g_new0(AdwNavigationPage *, keep + 1);
    pages[0] = g_list_model_get_item(stack, 0);
    for (guint i = 1; i < keep; i++)
        pages[i] = g_list_model_get_item(stack, n - keep + i);
    pages[keep] = page;

    /* replace() не анимирует переход, зато снимает вытесненные страницы
     * синхронно — вместе с их виджетами и обложками. */
    adw_navigation_view_replace(nav, pages, keep + 1);
    for (guint i = 0; i < keep; i++) g_object_unref(pages[i]);
    g_free(pages);
    g_object_unref(stack);
}

/* ================= размытый фон окна =================
 * Под содержимым рисуется растянутая по площади обложка играющего трека, поверх —
 * затемнение (тёмная тема) или подсветка (светлая), чтобы передний план оставался
 * читаемым. Контейнер оборачивает содержимое всего окна, поэтому обложка служит
 * фоном и медиатеки, а «акриловые» (полупрозрачные) поверхности диалогов и меню
 * просвечивают её сквозь себя.
 *
 * Размытие считается ОДИН РАЗ за смену трека (коробочный фильтр по мелкой копии
 * обложки, см. create_window_backdrop_texture) и растягивается на всё окно. В
 * кадре размывать нельзя: фон окна — предок всего контента, и его снимок
 * перестраивается при каждой прокрутке/перерисовке, из-за чего per-frame
 * gtk_snapshot_push_blur по всей площади и вызывал лаги. Коэффициенты фона окна
 * заданы здесь и НЕ зависят от бара плеера (BACKGROUND_* в bar_player.c). */
#define WINDOW_BACKGROUND_SIZE 64           /* размер декодирования обложки, px */
#define WINDOW_BACKGROUND_BLUR 8            /* радиус размытия фона окна (в px текстуры) */
#define WINDOW_BACKGROUND_SCRIM 0.60        /* затемнение в тёмной теме */
#define WINDOW_BACKGROUND_SCRIM_LIGHT 0.80  /* подсветка в светлой теме */

/* Общий приём отрисовки обложки-фона для фона окна и бара плеера. Растягивает
 * готовую (заранее размытую) текстуру «cover»-масштабом — заполняет площадь,
 * обрезая края, — и кладёт поверх затемнение (тёмная тема) либо подсветку
 * (светлая). Размытие выполняется заранее (ui_create_blurred_cover_texture). */
void ui_snapshot_cover_backdrop(GtkSnapshot *snapshot, GdkTexture *texture,
                                int width, int height,
                                double dark_scrim, double light_scrim) {
    if (!texture || width <= 0 || height <= 0) return;

    int tw = gdk_texture_get_width(texture);
    int th = gdk_texture_get_height(texture);

    graphene_rect_t bounds;
    double tex_ratio = (double)tw / (double)th;
    double area_ratio = (double)width / (double)height;
    if (tex_ratio > area_ratio) {
        double bw = height * tex_ratio;
        bounds = GRAPHENE_RECT_INIT((width - bw) / 2.0, 0, bw, height);
    } else {
        double bh = width / tex_ratio;
        bounds = GRAPHENE_RECT_INIT(0, (height - bh) / 2.0, width, bh);
    }

    gtk_snapshot_append_texture(snapshot, texture, &bounds);

    gboolean dark = adw_style_manager_get_dark(adw_style_manager_get_default());
    graphene_rect_t full = GRAPHENE_RECT_INIT(0, 0, width, height);
    GdkRGBA scrim = dark ? (GdkRGBA){ 0.0, 0.0, 0.0, dark_scrim }
                         : (GdkRGBA){ 1.0, 1.0, 1.0, light_scrim };
    gtk_snapshot_append_color(snapshot, &scrim, &full);
}

#define TUNES_TYPE_BLUR_BACKDROP (tunes_blur_backdrop_get_type())
G_DECLARE_FINAL_TYPE(TunesBlurBackdrop, tunes_blur_backdrop, TUNES, BLUR_BACKDROP, GtkWidget)

struct _TunesBlurBackdrop {
    GtkWidget parent_instance;
    GtkWidget *child;
    GdkTexture *background;
    char *cover_path;
    gboolean enabled;
};

G_DEFINE_FINAL_TYPE(TunesBlurBackdrop, tunes_blur_backdrop, GTK_TYPE_WIDGET)

static void tunes_blur_backdrop_measure(GtkWidget *widget, GtkOrientation orientation,
                                        int for_size, int *minimum, int *natural,
                                        int *minimum_baseline, int *natural_baseline) {
    TunesBlurBackdrop *self = TUNES_BLUR_BACKDROP(widget);
    if (self->child) {
        gtk_widget_measure(self->child, orientation, for_size,
                           minimum, natural, minimum_baseline, natural_baseline);
    } else {
        if (minimum) *minimum = 0;
        if (natural) *natural = 0;
        if (minimum_baseline) *minimum_baseline = -1;
        if (natural_baseline) *natural_baseline = -1;
    }
}

static void tunes_blur_backdrop_allocate(GtkWidget *widget, int width, int height, int baseline) {
    TunesBlurBackdrop *self = TUNES_BLUR_BACKDROP(widget);
    if (self->child) {
        gtk_widget_allocate(self->child, width, height, baseline, NULL);
    }
}

/* Перерисовывает размытый фон под текущую обложку и состояние включённости. */
static void blur_backdrop_refresh_background(TunesBlurBackdrop *self) {
    g_clear_object(&self->background);
    if (self->enabled && self->cover_path && *self->cover_path) {
        self->background = ui_create_blurred_cover_texture(
            self->cover_path, WINDOW_BACKGROUND_SIZE, WINDOW_BACKGROUND_BLUR);
    }
    gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void tunes_blur_backdrop_snapshot(GtkWidget *widget, GtkSnapshot *snapshot) {
    TunesBlurBackdrop *self = TUNES_BLUR_BACKDROP(widget);

    if (self->enabled && self->background) {
        ui_snapshot_cover_backdrop(snapshot, self->background,
                                   gtk_widget_get_width(widget),
                                   gtk_widget_get_height(widget),
                                   WINDOW_BACKGROUND_SCRIM,
                                   WINDOW_BACKGROUND_SCRIM_LIGHT);
    }

    GTK_WIDGET_CLASS(tunes_blur_backdrop_parent_class)->snapshot(widget, snapshot);
}

static void tunes_blur_backdrop_dispose(GObject *object) {
    TunesBlurBackdrop *self = TUNES_BLUR_BACKDROP(object);
    g_clear_pointer(&self->child, gtk_widget_unparent);
    g_clear_object(&self->background);
    g_clear_pointer(&self->cover_path, g_free);
    G_OBJECT_CLASS(tunes_blur_backdrop_parent_class)->dispose(object);
}

static void tunes_blur_backdrop_class_init(TunesBlurBackdropClass *klass) {
    GObjectClass *object_class = G_OBJECT_CLASS(klass);
    object_class->dispose = tunes_blur_backdrop_dispose;

    GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
    widget_class->snapshot = tunes_blur_backdrop_snapshot;
}

static void tunes_blur_backdrop_init(TunesBlurBackdrop *self) {
    self->child = NULL;
    self->background = NULL;
    self->cover_path = NULL;
    self->enabled = TRUE;

    GtkLayoutManager *layout = gtk_custom_layout_new(NULL,
        tunes_blur_backdrop_measure, tunes_blur_backdrop_allocate);
    gtk_widget_set_layout_manager(GTK_WIDGET(self), layout);
}

GtkWidget *ui_create_blur_backdrop(GtkWidget *child) {
    TunesBlurBackdrop *self = g_object_new(TUNES_TYPE_BLUR_BACKDROP, NULL);
    if (child) {
        self->child = child;
        gtk_widget_set_parent(child, GTK_WIDGET(self));
    }
    return GTK_WIDGET(self);
}

void ui_blur_backdrop_set_cover(GtkWidget *backdrop, const char *cover_path) {
    if (!backdrop || !TUNES_IS_BLUR_BACKDROP(backdrop)) return;
    TunesBlurBackdrop *self = TUNES_BLUR_BACKDROP(backdrop);
    if (g_strcmp0(self->cover_path, cover_path) == 0) return;
    g_free(self->cover_path);
    self->cover_path = g_strdup(cover_path);
    blur_backdrop_refresh_background(self);
}

void ui_blur_backdrop_set_enabled(GtkWidget *backdrop, gboolean enabled) {
    if (!backdrop || !TUNES_IS_BLUR_BACKDROP(backdrop)) return;
    TunesBlurBackdrop *self = TUNES_BLUR_BACKDROP(backdrop);
    enabled = enabled != FALSE;
    if (self->enabled == enabled) return;
    self->enabled = enabled;
    blur_backdrop_refresh_background(self);
}

void ui_window_blur_apply(GtkWidget *window, gboolean enabled) {
    if (!window) return;
    if (enabled)
        gtk_widget_add_css_class(window, "tunes-window-blur");
    else
        gtk_widget_remove_css_class(window, "tunes-window-blur");
}

/* ================= единый CSS-провайдер приложения =================
 * Раньше каждый модуль заводил свой GtkCssProvider (10+ штук) и вешал его на
 * дисплей. GTK при каждом пересчёте стиля узла перебирает ВСЕ провайдеры
 * дисплея, поэтому десяток лишних провайдеров заметно удорожает пересчёт CSS
 * (а он идёт на каждом кадре для узлов с переходами и при ресайзе окна целиком).
 * Держим один провайдер и дописываем в него правила. */
static GtkCssProvider *s_app_css;
static GString *s_app_css_text;
static guint s_app_css_flush_id;

/* Загружаем накопленный CSS один раз за цикл главного потока, а не на каждое
 * добавление правил: gtk_css_provider_load_from_string перепарсивает всю строку
 * целиком, и повторные вызовы давали бы квадратичный объём разбора. Приоритет
 * HIGH_IDLE — выше перерисовки кадра, поэтому стили успевают примениться до
 * отрисовки. */
static gboolean app_css_flush(gpointer unused) {
    (void)unused;
    s_app_css_flush_id = 0;
    if (s_app_css && s_app_css_text)
        gtk_css_provider_load_from_string(s_app_css, s_app_css_text->str);
    return G_SOURCE_REMOVE;
}

void ui_css_add(const char *css) {
    if (!css || !*css) return;
    if (!s_app_css) {
        s_app_css = gtk_css_provider_new();
        s_app_css_text = g_string_new(NULL);
        gtk_style_context_add_provider_for_display(gdk_display_get_default(),
                                                   GTK_STYLE_PROVIDER(s_app_css),
                                                   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    }
    g_string_append(s_app_css_text, css);
    if (s_app_css_flush_id == 0)
        s_app_css_flush_id = g_idle_add_full(G_PRIORITY_HIGH_IDLE, app_css_flush, NULL, NULL);
}

/* ================= отступ под нижним плеер-баром =================
 * AdwBottomSheet рисует нижний бар ПОВЕРХ содержимого и не резервирует под него
 * место, из-за чего низ прокручиваемых списков уходит под бар. Сжимать контент
 * (например, margin'ом у всего содержимого) нельзя: при закрытии шторки бар на
 * пружинной анимации с перебегом опускается ниже точки покоя и на мгновение
 * оголяет освободившуюся полосу (пустой фон AdwBin).
 *
 * Поэтому место резервируем ВНУТРИ прокрутки: нижний отступ навешивается на
 * содержимое «страничных» скроллов (класс .tunes-bottom-inset), а величина
 * берётся из AdwBottomSheet:bottom-bar-height (меняется при смене раскладки
 * бара). Именно padding, а не margin: GtkScrolledWindow игнорирует margin
 * ребёнка для scrollable-детей (GtkColumnView/GtkGridView), а padding входит в
 * измеряемый размер виджета и потому удлиняет прокручиваемый экстент. */
void ui_add_bottom_inset(GtkWidget *content) {
    if (content) gtk_widget_add_css_class(content, "tunes-bottom-inset");
}

/* Отдельный провайдер для изменяемого правила: единый провайдер приложения
 * (см. ui_css_add) копит текст и перепарсивает его целиком, а это правило
 * переписывается при каждой смене высоты бара. Провайдер каждый раз создаётся
 * заново и старый снимается: перезагрузка того же объекта через
 * gtk_css_provider_load_from_string не инвалидирует уже посчитанный стиль
 * (измерение остаётся прежним), а добавление нового провайдера — инвалидирует. */
static GtkCssProvider *s_inset_css;
static int s_inset_px = -1;

void ui_set_bottom_inset(int px) {
    px = MAX(px, 0);
    if (s_inset_css && s_inset_px == px) return;

    char *css = g_strdup_printf(".tunes-bottom-inset { padding-bottom: %dpx; }", px);
    GtkCssProvider *old = s_inset_css;
    s_inset_css = gtk_css_provider_new();
    gtk_css_provider_load_from_string(s_inset_css, css);
    gtk_style_context_add_provider_for_display(gdk_display_get_default(),
                                               GTK_STYLE_PROVIDER(s_inset_css),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    if (old) {
        gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
                                                      GTK_STYLE_PROVIDER(old));
        g_object_unref(old);
    }
    g_free(css);
    s_inset_px = px;
}

/* ================= общие дизайн-токены =================
 * Единый набор именованных цветов и утилитарных классов, чтобы одинаковые
 * значения (красное «любимое», фон просмотра обложки, hover карточек, рамка
 * играющего) не дублировались по файлам. Значения переживают смену темы: цвета,
 * зависящие от темы, задаются через @accent_color и т.п. */
void ui_theme_init(void) {
    static gboolean loaded = FALSE;
    if (loaded) return;
    loaded = TRUE;

    ui_css_add(
        "@define-color tunes_favorite #e01b24;"
        "@define-color tunes_viewer_bg #000000;"
        /* Закрашенное сердечко (трек/альбом/исполнитель в «Любимых») — красное. */
        ".tunes-favorite, .tunes-favorite image { color: @tunes_favorite; }"
        /* Цвет «эквалайзера» — акцент системы (столбики рисуются в его цвет). */
        ".tunes-equalizer { color: @accent_color; }"
        /* «Акриловый» вид: пока у окна стоит класс tunes-window-blur (см.
         * ui_window_blur_apply), поверхности просвечивают размытую обложку-фон.
         * Переменные libadwaita заданы на :root окна и наследуются всеми
         * потомками (диалоги и поповеры — тоже в дереве окна).
         *
         * `--view-bg-color` делаем ПОЛНОСТЬЮ прозрачным, а не полупрозрачным:
         * фон контента в libadwaita складывается из нескольких `view`-слоёв
         * (AdwToolbarView с классом .view + вложенный GtkGridView/GtkListView,
         * который тоже получает .view). При полупрозрачном цвете эти слои
         * складывались бы, и область контента темнела бы сильнее, чем плоская
         * (прозрачная) шапка того же раздела — отсюда был видимый стык фона
         * шапки и контента. Прозрачный цвет убирает двойное наложение: и шапка,
         * и контент показывают одну и ту же размытую подложку со затемнением.
         * Сам `--window-bg-color` не трогаем: он красит фон окна под размытым
         * слоем (скруглённые углы), а для sheet'ов диалогов есть отдельное
         * правило ниже. */
        "window.tunes-window-blur {"
        "  --view-bg-color: transparent;"
        "  --headerbar-bg-color: color-mix(in srgb, @headerbar_bg_color 45%, transparent);"
        "  --headerbar-backdrop-color: color-mix(in srgb, @headerbar_backdrop_color 45%, transparent);"
        "  --sidebar-bg-color: color-mix(in srgb, @sidebar_bg_color 55%, transparent);"
        "  --sidebar-backdrop-color: color-mix(in srgb, @sidebar_backdrop_color 55%, transparent);"
        "  --secondary-sidebar-bg-color: color-mix(in srgb, @secondary_sidebar_bg_color 55%, transparent);"
        "  --secondary-sidebar-backdrop-color: color-mix(in srgb, @secondary_sidebar_backdrop_color 55%, transparent);"
        "  --card-bg-color: color-mix(in srgb, @card_bg_color 60%, transparent);"
        "  --popover-bg-color: color-mix(in srgb, @popover_bg_color 78%, transparent);"
        "  --popover-shade-color: color-mix(in srgb, @popover_shade_color 60%, transparent);"
        "}"
        "window.tunes-window-blur dialog sheet {"
        "  background-color: color-mix(in srgb, @window_bg_color 72%, transparent);"
        "}");
}

/* ================= индикатор воспроизведения («эквалайзер») =================
 * Три столбика разной высоты, колеблющиеся по синусоиде. Рисуется прямо в
 * snapshot (без дочерних виджетов), поэтому не дёргает раскладку. Анимация идёт
 * только пока виджет виден: тик-колбэк вешается на map и снимается на unmap —
 * скрытая строка не тратит кадры. Цвет берём из CSS (класс .tunes-equalizer
 * → @accent_color), чтобы индикатор следовал теме и акценту системы. */
#define TUNES_TYPE_EQUALIZER (tunes_equalizer_get_type())
G_DECLARE_FINAL_TYPE(TunesEqualizer, tunes_equalizer, TUNES, EQUALIZER, GtkWidget)

struct _TunesEqualizer {
    GtkWidget parent_instance;
    guint tick_id;
    double phase;
};

G_DEFINE_FINAL_TYPE(TunesEqualizer, tunes_equalizer, GTK_TYPE_WIDGET)

#define EQ_BARS   3
#define EQ_WIDTH  14
#define EQ_HEIGHT 14
#define EQ_BAR_W  3.0

/* Глобальное состояние воспроизведения: эквалайзер анимируется только когда
 * трек действительно играет; на паузе столбики замирают. Обновляется из
 * on_player_updated() при каждом изменении состояния плеера. */
static gboolean s_equalizer_playing = FALSE;

void ui_set_playing_state(gboolean playing) {
    s_equalizer_playing = playing;
}

static gboolean tunes_equalizer_tick(GtkWidget *widget, GdkFrameClock *clock,
                                        gpointer user_data) {
    (void)clock; (void)user_data;
    TunesEqualizer *self = TUNES_EQUALIZER(widget);
    /* На паузе не двигаем фазу и не перерисовываем — столбики замирают. */
    if (!s_equalizer_playing) return G_SOURCE_CONTINUE;
    self->phase += 0.012;
    if (self->phase > 1.0e6) self->phase = 0.0;
    gtk_widget_queue_draw(widget);
    return G_SOURCE_CONTINUE;
}

static void tunes_equalizer_map(GtkWidget *widget) {
    TunesEqualizer *self = TUNES_EQUALIZER(widget);
    if (self->tick_id == 0) {
        self->tick_id = gtk_widget_add_tick_callback(
            widget, tunes_equalizer_tick, NULL, NULL);
    }
    GTK_WIDGET_CLASS(tunes_equalizer_parent_class)->map(widget);
}

static void tunes_equalizer_unmap(GtkWidget *widget) {
    TunesEqualizer *self = TUNES_EQUALIZER(widget);
    if (self->tick_id) {
        gtk_widget_remove_tick_callback(widget, self->tick_id);
        self->tick_id = 0;
    }
    GTK_WIDGET_CLASS(tunes_equalizer_parent_class)->unmap(widget);
}

static void tunes_equalizer_measure(GtkWidget *widget, GtkOrientation orientation,
                                       int for_size, int *minimum, int *natural,
                                       int *minimum_baseline, int *natural_baseline) {
    (void)widget; (void)for_size;
    int size = (orientation == GTK_ORIENTATION_HORIZONTAL) ? EQ_WIDTH : EQ_HEIGHT;
    if (minimum) *minimum = size;
    if (natural) *natural = size;
    if (minimum_baseline) *minimum_baseline = -1;
    if (natural_baseline) *natural_baseline = -1;
}

/* Треугольная волна в [0,1] без libm (sin тянул бы зависимость от -lm): берём
 * дробную часть фазы и «отражаем» вторую половину периода. */
static double eq_triangle(double phase) {
    double frac = phase - (double)(long)phase; /* phase >= 0 */
    return (frac < 0.5) ? frac * 2.0 : (1.0 - frac) * 2.0;
}

static void tunes_equalizer_snapshot(GtkWidget *widget, GtkSnapshot *snapshot) {
    TunesEqualizer *self = TUNES_EQUALIZER(widget);

    int w = gtk_widget_get_width(widget);
    int h = gtk_widget_get_height(widget);
    if (w <= 0 || h <= 0) return;

    GdkRGBA color;
    gtk_widget_get_color(widget, &color);

    double bw = EQ_BAR_W;
    double gap = (w - EQ_BARS * bw) / (EQ_BARS + 1);
    if (gap < 0) gap = 0;

    for (int i = 0; i < EQ_BARS; i++) {
        /* Каждый столбик со своим сдвигом фазы — столбики колеблются не синхронно. */
        double f = 0.30 + 0.70 * eq_triangle(self->phase + i * 0.41);
        double bh = f * h;
        if (bh < 2) bh = 2;
        double x = gap + i * (bw + gap);
        graphene_rect_t r = GRAPHENE_RECT_INIT((float)x, (float)(h - bh), (float)bw, (float)bh);
        gtk_snapshot_append_color(snapshot, &color, &r);
    }
}

static void tunes_equalizer_class_init(TunesEqualizerClass *klass) {
    GtkWidgetClass *wc = GTK_WIDGET_CLASS(klass);
    wc->snapshot = tunes_equalizer_snapshot;
    wc->map = tunes_equalizer_map;
    wc->unmap = tunes_equalizer_unmap;
    wc->measure = tunes_equalizer_measure;
}

static void tunes_equalizer_init(TunesEqualizer *self) {
    self->tick_id = 0;
    self->phase = 0.0;
    gtk_widget_set_halign(GTK_WIDGET(self), GTK_ALIGN_CENTER);
    gtk_widget_set_valign(GTK_WIDGET(self), GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(GTK_WIDGET(self), FALSE);
    gtk_widget_set_vexpand(GTK_WIDGET(self), FALSE);
    gtk_widget_add_css_class(GTK_WIDGET(self), "tunes-equalizer");
}

GtkWidget *ui_create_equalizer(void) {
    return g_object_new(TUNES_TYPE_EQUALIZER, NULL);
}

/* ================= плавное увеличение по наведению =================
 * Обёртка над ребёнком, увеличивающая его при наведении курсора. Масштаб
 * применяется только при отрисовке (snapshot), поэтому раскладка не меняется.
 * Нужна обложке шапки: клик открывает просмотр, а лёгкое увеличение подсказывает
 * интерактивность. */
#define TUNES_TYPE_HOVER_SCALE (tunes_hover_scale_get_type())
G_DECLARE_FINAL_TYPE(TunesHoverScale, tunes_hover_scale, TUNES, HOVER_SCALE, GtkWidget)

struct _TunesHoverScale {
    GtkWidget parent_instance;
    GtkWidget *child;
    double scale;
    double target;
    guint tick_id;
};

G_DEFINE_FINAL_TYPE(TunesHoverScale, tunes_hover_scale, GTK_TYPE_WIDGET)

#define HOVER_SCALE_MAX 1.05

static gboolean hover_scale_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data) {
    (void)clock; (void)user_data;
    TunesHoverScale *self = TUNES_HOVER_SCALE(widget);
    double diff = self->target - self->scale;
    self->scale += diff * 0.22;
    double mag = diff < 0 ? -diff : diff;
    if (mag < 0.0015) {
        self->scale = self->target;
        self->tick_id = 0;
        gtk_widget_queue_draw(widget);
        return G_SOURCE_REMOVE;
    }
    gtk_widget_queue_draw(widget);
    return G_SOURCE_CONTINUE;
}

static void hover_scale_set_target(TunesHoverScale *self, double target) {
    self->target = target;
    if (self->tick_id == 0) {
        self->tick_id = gtk_widget_add_tick_callback(GTK_WIDGET(self), hover_scale_tick,
                                                     NULL, NULL);
    }
}

static void on_hover_scale_enter(GtkEventControllerMotion *c, double x, double y, gpointer u) {
    (void)c; (void)x; (void)y;
    hover_scale_set_target(u, HOVER_SCALE_MAX);
}

static void on_hover_scale_leave(GtkEventControllerMotion *c, gpointer u) {
    (void)c;
    hover_scale_set_target(u, 1.0);
}

static void tunes_hover_scale_measure(GtkWidget *widget, GtkOrientation orientation,
                                         int for_size, int *minimum, int *natural,
                                         int *minimum_baseline, int *natural_baseline) {
    TunesHoverScale *self = TUNES_HOVER_SCALE(widget);
    if (self->child) {
        gtk_widget_measure(self->child, orientation, for_size, minimum, natural,
                           minimum_baseline, natural_baseline);
    } else {
        if (minimum) *minimum = 0;
        if (natural) *natural = 0;
    }
}

static void tunes_hover_scale_size_allocate(GtkWidget *widget, int width, int height,
                                               int baseline) {
    TunesHoverScale *self = TUNES_HOVER_SCALE(widget);
    if (self->child) gtk_widget_allocate(self->child, width, height, baseline, NULL);
}

static void tunes_hover_scale_snapshot(GtkWidget *widget, GtkSnapshot *snapshot) {
    TunesHoverScale *self = TUNES_HOVER_SCALE(widget);
    if (!self->child) return;
    if (self->scale == 1.0) {
        gtk_widget_snapshot_child(widget, self->child, snapshot);
        return;
    }
    /* Масштаб вокруг центра: сдвиг в центр, масштаб, сдвиг обратно. */
    int w = gtk_widget_get_width(widget);
    int h = gtk_widget_get_height(widget);
    gtk_snapshot_save(snapshot);
    gtk_snapshot_translate(snapshot, &GRAPHENE_POINT_INIT(w / 2.0f, h / 2.0f));
    gtk_snapshot_scale(snapshot, (float)self->scale, (float)self->scale);
    gtk_snapshot_translate(snapshot, &GRAPHENE_POINT_INIT(-w / 2.0f, -h / 2.0f));
    gtk_widget_snapshot_child(widget, self->child, snapshot);
    gtk_snapshot_restore(snapshot);
}

static void tunes_hover_scale_dispose(GObject *object) {
    TunesHoverScale *self = TUNES_HOVER_SCALE(object);
    if (self->tick_id) {
        gtk_widget_remove_tick_callback(GTK_WIDGET(self), self->tick_id);
        self->tick_id = 0;
    }
    g_clear_pointer(&self->child, gtk_widget_unparent);
    G_OBJECT_CLASS(tunes_hover_scale_parent_class)->dispose(object);
}

static void tunes_hover_scale_class_init(TunesHoverScaleClass *klass) {
    GtkWidgetClass *wc = GTK_WIDGET_CLASS(klass);
    wc->measure = tunes_hover_scale_measure;
    wc->size_allocate = tunes_hover_scale_size_allocate;
    wc->snapshot = tunes_hover_scale_snapshot;
    G_OBJECT_CLASS(klass)->dispose = tunes_hover_scale_dispose;
}

static void tunes_hover_scale_init(TunesHoverScale *self) {
    self->child = NULL;
    self->scale = 1.0;
    self->target = 1.0;
    self->tick_id = 0;
    GtkEventController *motion = gtk_event_controller_motion_new();
    g_signal_connect(motion, "enter", G_CALLBACK(on_hover_scale_enter), self);
    g_signal_connect(motion, "leave", G_CALLBACK(on_hover_scale_leave), self);
    gtk_widget_add_controller(GTK_WIDGET(self), motion);
}

GtkWidget *ui_create_hover_scale(GtkWidget *child) {
    TunesHoverScale *self = g_object_new(TUNES_TYPE_HOVER_SCALE, NULL);
    self->child = child;
    gtk_widget_set_parent(child, GTK_WIDGET(self));
    return GTK_WIDGET(self);
}

/* ================= просмотр обложки =================
 * Показывает обложку крупно поверх содержимого окна (отдельный слой, без
 * затемнения). Клик по области вокруг обложки закрывает просмотр, клик по самой
 * обложке — нет; также закрывает Esc. Окно подстраивается под пропорции обложки.
 * Слой создаётся один раз на хост-оверлей окна (см. ui_set_cover_viewer_host). */
static GtkOverlay *cover_viewer_host;
static GtkWidget *cover_viewer_root; /* прозрачный слой на всё окно */
static GtkWidget *cover_viewer_slot; /* место под обложку (по центру) */
static GtkWidget *cover_viewer_pic;  /* текущая обложка, либо NULL */

static void cover_viewer_hide(void) {
    if (!cover_viewer_root) return;
    if (cover_viewer_pic) {
        gtk_box_remove(GTK_BOX(cover_viewer_slot), cover_viewer_pic);
        cover_viewer_pic = NULL;
    }
    gtk_widget_set_visible(cover_viewer_root, FALSE);
}

/* Клик по свободной области вокруг обложки закрывает просмотр. */
static void on_cover_viewer_bg_click(GtkGestureClick *gesture, int n_press,
                                     double x, double y, gpointer user_data) {
    (void)gesture; (void)n_press; (void)x; (void)y; (void)user_data;
    cover_viewer_hide();
}

/* Клик по самой обложке ничего не делает и не доходит до фонового обработчика. */
static void on_cover_viewer_cover_click(GtkGestureClick *gesture, int n_press,
                                        double x, double y, gpointer user_data) {
    (void)n_press; (void)x; (void)y; (void)user_data;
    gtk_gesture_set_state(GTK_GESTURE(gesture), GTK_EVENT_SEQUENCE_CLAIMED);
}

static gboolean on_cover_viewer_key(GtkEventControllerKey *ctrl, guint keyval,
                                    guint keycode, GdkModifierType state,
                                    gpointer user_data) {
    (void)ctrl; (void)keycode; (void)state; (void)user_data;
    if (keyval == GDK_KEY_Escape) {
        cover_viewer_hide();
        return TRUE;
    }
    return FALSE;
}

void ui_set_cover_viewer_host(GtkOverlay *host) {
    if (cover_viewer_host || !host) return;
    cover_viewer_host = host;

    cover_viewer_root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(cover_viewer_root, GTK_ALIGN_FILL);
    gtk_widget_set_valign(cover_viewer_root, GTK_ALIGN_FILL);
    gtk_widget_set_focusable(cover_viewer_root, TRUE);
    /* Фон без заливки: затемнения нет, но область ловит клики. */
    GtkGesture *bg = gtk_gesture_click_new();
    g_signal_connect(bg, "pressed", G_CALLBACK(on_cover_viewer_bg_click), NULL);
    gtk_widget_add_controller(cover_viewer_root, GTK_EVENT_CONTROLLER(bg));

    cover_viewer_slot = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(cover_viewer_slot, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(cover_viewer_slot, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(cover_viewer_slot, TRUE);
    gtk_widget_set_vexpand(cover_viewer_slot, TRUE);
    gtk_box_append(GTK_BOX(cover_viewer_root), cover_viewer_slot);

    GtkEventController *key = gtk_event_controller_key_new();
    g_signal_connect(key, "key-pressed", G_CALLBACK(on_cover_viewer_key), NULL);
    gtk_widget_add_controller(cover_viewer_root, key);

    gtk_widget_set_visible(cover_viewer_root, FALSE);
    gtk_overlay_add_overlay(host, cover_viewer_root);
}

void ui_cover_viewer_present(GtkWindow *parent, const char *cover_path,
                             const char *title, const char *subtitle) {
    (void)parent; (void)title; (void)subtitle; /* подпись не показываем */
    if (!cover_path || !*cover_path || !cover_viewer_host) return;

    if (cover_viewer_pic) {
        gtk_box_remove(GTK_BOX(cover_viewer_slot), cover_viewer_pic);
        cover_viewer_pic = NULL;
    }

    /* Размер обложки — по её пропорциям: квадратная обложка даёт квадрат, широкая
     * или высокая — соответствующий прямоугольник. */
    GdkTexture *tex = ui_create_cover_texture(cover_path, 640);
    if (!tex) return;

    int tw = gdk_texture_get_width(tex);
    int th = gdk_texture_get_height(tex);
    int max_side = 560;
    int w, h;
    if (tw >= th) {
        w = max_side;
        h = MAX(1, (int)((gint64)max_side * th / tw));
    } else {
        h = max_side;
        w = MAX(1, (int)((gint64)max_side * tw / th));
    }

    GtkWidget *pic = gtk_picture_new_for_paintable(GDK_PAINTABLE(tex));
    g_object_unref(tex);
    gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_CONTAIN);
    gtk_picture_set_can_shrink(GTK_PICTURE(pic), TRUE);
    gtk_widget_set_halign(pic, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(pic, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(pic, FALSE);
    gtk_widget_set_vexpand(pic, FALSE);
    gtk_widget_set_size_request(pic, w, h);

    GtkGesture *cover_click = gtk_gesture_click_new();
    g_signal_connect(cover_click, "pressed", G_CALLBACK(on_cover_viewer_cover_click), NULL);
    gtk_widget_add_controller(pic, GTK_EVENT_CONTROLLER(cover_click));

    gtk_box_append(GTK_BOX(cover_viewer_slot), pic);
    cover_viewer_pic = pic;

    gtk_widget_set_visible(cover_viewer_root, TRUE);
    gtk_widget_grab_focus(cover_viewer_root);
}

GtkWidget *ui_create_sidebar_row_content(const char *title, const char *icon_name) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_set_margin_top(box, 8);
    gtk_widget_set_margin_bottom(box, 8);
    gtk_widget_set_margin_start(box, 6);
    gtk_widget_set_margin_end(box, 6);

    GtkWidget *icon = gtk_image_new_from_icon_name(icon_name);
    GtkWidget *label = gtk_label_new(title);
    gtk_label_set_xalign(GTK_LABEL(label), 0.0);
    /* Длинные названия обрезаем многоточием, а не растягиваем боковую панель. */
    gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
    gtk_widget_set_hexpand(label, TRUE);

    gtk_box_append(GTK_BOX(box), icon);
    gtk_box_append(GTK_BOX(box), label);
    return box;
}

GtkWidget *ui_create_sidebar_row(const char *page_id, const char *title, const char *icon_name) {
    GtkWidget *row = gtk_list_box_row_new();
    gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row),
                               ui_create_sidebar_row_content(title, icon_name));
    g_object_set_data_full(G_OBJECT(row), "page-id", g_strdup(page_id), g_free);

    return row;
}

GtkWidget *ui_create_sidebar_section_header(const char *title, GtkWidget *suffix) {
    GtkWidget *row = gtk_list_box_row_new();
    /* Подзаголовок — только визуальный разделитель, его нельзя выбрать или
     * активировать. */
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), FALSE);
    gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(row), FALSE);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_margin_top(box, 12);
    gtk_widget_set_margin_bottom(box, 3);
    gtk_widget_set_margin_start(box, 12);
    gtk_widget_set_margin_end(box, 6);

    GtkWidget *label = gtk_label_new(title);
    gtk_label_set_xalign(GTK_LABEL(label), 0.0);
    gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
    gtk_widget_add_css_class(label, "dim-label");
    gtk_widget_add_css_class(label, "caption-heading");
    gtk_widget_set_hexpand(label, TRUE);

    gtk_box_append(GTK_BOX(box), label);
    if (suffix) gtk_box_append(GTK_BOX(box), suffix);

    gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), box);
    return row;
}

void ui_set_row_playing(AdwActionRow *row, gboolean is_playing) {
    GtkWidget *w = GTK_WIDGET(row);
    GtkWidget *existing_icon = g_object_get_data(G_OBJECT(row), "playing-icon");

    if (is_playing) {
        gtk_widget_add_css_class(w, "accent");
        if (!existing_icon) {
            GtkWidget *icon = ui_create_equalizer();
            adw_action_row_add_prefix(row, icon);
            g_object_set_data(G_OBJECT(row), "playing-icon", icon);
        }
    } else {
        gtk_widget_remove_css_class(w, "accent");
        if (existing_icon) {
            adw_action_row_remove(row, existing_icon);
            g_object_set_data(G_OBJECT(row), "playing-icon", NULL);
        }
    }
}

GtkWidget *ui_create_content_header(AdwOverlaySplitView *split_view) {
    AdwHeaderBar *hb = ADW_HEADER_BAR(adw_header_bar_new());
    adw_header_bar_set_show_start_title_buttons(hb, FALSE);

    GtkWidget *toggle_btn = gtk_toggle_button_new();
    gtk_button_set_icon_name(GTK_BUTTON(toggle_btn), "sidebar-show-symbolic");
    gtk_widget_set_tooltip_text(toggle_btn, _("Боковая панель"));
    g_object_bind_property(split_view, "show-sidebar",
                           toggle_btn, "active",
                           G_BINDING_BIDIRECTIONAL | G_BINDING_SYNC_CREATE);
    g_object_bind_property(split_view, "collapsed",
                           toggle_btn, "visible",
                           G_BINDING_SYNC_CREATE);
    adw_header_bar_pack_start(hb, toggle_btn);

    return GTK_WIDGET(hb);
}

GtkWidget *ui_content_header_title(GtkWidget *header_bar, const char *title) {
    /* Свой титул вместо AdwWindowTitle: название и счётчик раздельными метками,
     * чтобы счётчик можно было показать приглушённым (dim-label). */
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *title_lbl = gtk_label_new(title);
    gtk_label_set_ellipsize(GTK_LABEL(title_lbl), PANGO_ELLIPSIZE_END);
    GtkWidget *count_lbl = gtk_label_new("");
    gtk_widget_add_css_class(count_lbl, "dim-label");

    gtk_box_append(GTK_BOX(box), title_lbl);
    gtk_box_append(GTK_BOX(box), count_lbl);
    g_object_set_data(G_OBJECT(box), "tunes-title-label", title_lbl);
    g_object_set_data(G_OBJECT(box), "tunes-count-label", count_lbl);

    adw_header_bar_set_title_widget(ADW_HEADER_BAR(header_bar), box);
    return box;
}

void ui_content_header_set_count(GtkWidget *title_widget, const char *title, guint count) {
    if (!title_widget) return;
    GtkWidget *title_lbl = g_object_get_data(G_OBJECT(title_widget), "tunes-title-label");
    GtkWidget *count_lbl = g_object_get_data(G_OBJECT(title_widget), "tunes-count-label");
    if (title_lbl && title) gtk_label_set_text(GTK_LABEL(title_lbl), title);
    if (count_lbl) {
        if (count > 0) {
            char *s = g_strdup_printf("· %u", count);
            gtk_label_set_text(GTK_LABEL(count_lbl), s);
            g_free(s);
        } else {
            gtk_label_set_text(GTK_LABEL(count_lbl), "");
        }
    }
}

GtkWidget *ui_create_play_shuffle_group(GtkWidget **out_play_btn,
                                        GtkWidget **out_shuffle_btn) {
    /* Класс linked склеивает кнопки в единый блок, как у split-button: общая
     * рамка, внешние скругления только у крайних частей. */
    GtkWidget *group = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(group, "linked");
    gtk_widget_set_valign(group, GTK_ALIGN_CENTER);

    GtkWidget *play = gtk_button_new_from_icon_name("media-playback-start-symbolic");
    gtk_widget_set_tooltip_text(play, _("Воспроизвести"));
    gtk_widget_add_css_class(play, "suggested-action");
    gtk_widget_set_valign(play, GTK_ALIGN_CENTER);

    GtkWidget *shuffle = gtk_toggle_button_new();
    gtk_button_set_icon_name(GTK_BUTTON(shuffle), "media-playlist-shuffle-symbolic");
    gtk_widget_set_tooltip_text(shuffle, _("Перемешать"));
    gtk_widget_set_valign(shuffle, GTK_ALIGN_CENTER);

    gtk_box_append(GTK_BOX(group), play);
    gtk_box_append(GTK_BOX(group), shuffle);

    if (out_play_btn) *out_play_btn = play;
    if (out_shuffle_btn) *out_shuffle_btn = shuffle;
    return group;
}

/* ================= Асинхронный кэш обложек =================
 * Декодирование обложек альбомов (нередко 800x800 и несколько мегабайт) на
 * главном потоке занимает десятки миллисекунд на файл. При построении списков
 * GTK привязывает сотни элементов сразу, поэтому синхронное декодирование
 * надолго замораживает старт. Декодируем в фоновом пуле под реальный масштаб
 * экрана, кэшируем готовые текстуры по (путь, размер в пикселях) и обновляем
 * виджеты по готовности. Все обращения к кэшу и спискам ожидающих — только в
 * главном потоке. */

typedef struct {
    char *key;
    char *path;
    int target;        /* размер декодирования в пикселях (логический размер × масштаб) */
} CoverDecode;

typedef struct {
    char *key;
    GdkPixbuf *pixbuf;
} CoverResult;

/* Запись кэша: текстура и её реальный размер в байтах. Текстура удерживает
 * исходный pixbuf (через GBytes), поэтому учитываем rowstride × height, а не
 * приблизительную RGBA-оценку. */
typedef struct {
    GdkTexture *texture;
    gsize bytes;
} CoverEntry;

static void cover_entry_free(gpointer data) {
    CoverEntry *e = data;
    g_object_unref(e->texture);
    g_free(e);
}

static GHashTable *cover_cache;    /* "путь\x1fпиксели" -> CoverEntry* (принадлежит кэшу) */
static GHashTable *cover_waiters;  /* "путь\x1fпиксели" -> GPtrArray<GtkPicture*> */
static GThreadPool *cover_pool;
static GQueue *cover_lru;          /* ключи в порядке использования: голова — самый старый */
static GHashTable *cover_lru_nodes;/* ключ -> GList* (узел в cover_lru) для O(1) доступа */
static gsize cover_cache_bytes;    /* суммарный размер удерживаемых текстур, реальные байты */
static guint cover_cache_count;    /* число записей в кэше */

/* Ограничиваем кэш по ПАМЯТИ, а не по числу записей: крупные обложки
 * (крупный зум альбомов) занимают мегабайты каждая. При переполнении вытесняется
 * самая давно использованная запись (LRU). Лимит по числу оставляем как страховку
 * от распухания на множестве мелких текстур. Бюджет снижен до 32 МБ: заметная
 * часть пикового потребления приходилась именно на кэш обложек. */
#define COVER_CACHE_MAX_BYTES ((gsize)32 * 1024 * 1024)
#define COVER_CACHE_MAX_ENTRIES 2000

static void cover_decode_worker(gpointer data, gpointer user_data);

static void cover_cache_touch(const char *key) {
    /* Узел ищем через хэш: линейный поиск по очереди на каждый показ обложки
     * (при прокрутке — сотни раз в секунду) заметно подтормаживал бы. */
    GList *node = g_hash_table_lookup(cover_lru_nodes, key);
    if (node) {
        g_queue_unlink(cover_lru, node);
        g_queue_push_tail_link(cover_lru, node);
    }
}

static void cover_cache_evict_one(void) {
    char *oldest = g_queue_pop_head(cover_lru);
    if (!oldest) return;
    g_hash_table_remove(cover_lru_nodes, oldest);
    CoverEntry *e = g_hash_table_lookup(cover_cache, oldest);
    if (e) {
        cover_cache_bytes -= e->bytes;
        if (cover_cache_count > 0) cover_cache_count--;
    }
    g_hash_table_remove(cover_cache, oldest); /* освобождает запись и текстуру */
    g_free(oldest);
}

static void cover_cache_store(const char *key, GdkTexture *texture, gsize bytes) {
    /* Защита от повторной вставки того же ключа (обычно исключена вызовами):
     * снимаем старый узел LRU, чтобы не дублировать его в очереди и хэше. */
    if (g_hash_table_contains(cover_lru_nodes, key)) {
        GList *node = g_hash_table_lookup(cover_lru_nodes, key);
        if (node) g_queue_delete_link(cover_lru, node);
        g_hash_table_remove(cover_lru_nodes, key);
        CoverEntry *old = g_hash_table_lookup(cover_cache, key);
        if (old) {
            cover_cache_bytes -= old->bytes;
            if (cover_cache_count > 0) cover_cache_count--;
        }
    }

    while (!g_queue_is_empty(cover_lru) &&
           (cover_cache_count >= COVER_CACHE_MAX_ENTRIES ||
            cover_cache_bytes + bytes > COVER_CACHE_MAX_BYTES)) {
        cover_cache_evict_one();
    }
    CoverEntry *entry = g_new0(CoverEntry, 1);
    entry->texture = g_object_ref(texture);
    entry->bytes = bytes;
    g_hash_table_replace(cover_cache, g_strdup(key), entry);
    g_queue_push_tail(cover_lru, g_strdup(key));
    g_hash_table_insert(cover_lru_nodes, g_strdup(key), cover_lru->tail);
    cover_cache_bytes += bytes;
    cover_cache_count++;
}

static void cover_loader_init(void) {
    if (cover_pool) return;
    cover_cache = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, cover_entry_free);
    cover_waiters = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
                                          (GDestroyNotify)g_ptr_array_unref);
    cover_lru = g_queue_new();
    cover_lru_nodes = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    cover_cache_bytes = 0;
    cover_cache_count = 0;
    cover_pool = g_thread_pool_new(cover_decode_worker, NULL, 2, FALSE, NULL);
}

static GdkTexture *pixbuf_to_texture(GdkPixbuf *pixbuf) {
    int width = gdk_pixbuf_get_width(pixbuf);
    int height = gdk_pixbuf_get_height(pixbuf);
    int stride = gdk_pixbuf_get_rowstride(pixbuf);
    gboolean has_alpha = gdk_pixbuf_get_has_alpha(pixbuf);
    gsize len = (gsize)stride * height;

    GBytes *bytes = g_bytes_new_with_free_func(
        gdk_pixbuf_get_pixels(pixbuf), len, g_object_unref, g_object_ref(pixbuf));

    GdkTexture *texture = gdk_memory_texture_new(
        width, height,
        has_alpha ? GDK_MEMORY_R8G8B8A8 : GDK_MEMORY_R8G8B8,
        bytes, stride);
    g_bytes_unref(bytes);
    return texture;
}

static gboolean cover_decode_done(gpointer data) {
    CoverResult *res = data;

    GdkTexture *texture = NULL;
    gsize bytes = 0;
    if (res->pixbuf) {
        /* Реальный размер удерживаемого буфера: текстура ссылается на пиксели
         * pixbuf, а не копирует их. */
        bytes = (gsize)gdk_pixbuf_get_rowstride(res->pixbuf) *
                (gsize)gdk_pixbuf_get_height(res->pixbuf);
        texture = pixbuf_to_texture(res->pixbuf);
        g_object_unref(res->pixbuf);
    }

    GPtrArray *waiters = g_hash_table_lookup(cover_waiters, res->key);
    if (waiters) {
        if (texture) {
            for (guint i = 0; i < waiters->len; i++) {
                gtk_picture_set_paintable(GTK_PICTURE(g_ptr_array_index(waiters, i)),
                                          GDK_PAINTABLE(texture));
            }
            if (!g_hash_table_contains(cover_cache, res->key)) {
                cover_cache_store(res->key, texture, bytes);
            }
        }
        /* Снимаем запись ожидания: удаление освободит массив и разыменует виджеты. */
        g_hash_table_remove(cover_waiters, res->key);
    }

    if (texture) g_object_unref(texture);
    g_free(res->key);
    g_free(res);
    return G_SOURCE_REMOVE;
}

static void cover_decode_worker(gpointer data, gpointer user_data) {
    (void)user_data;
    CoverDecode *job = data;

    /* Размер декодирования (в пикселях) уже посчитан с учётом масштаба экрана. */
    int target = job->target;
    GError *err = NULL;
    GdkPixbuf *pix = gdk_pixbuf_new_from_file_at_scale(job->path, target, target, TRUE, &err);
    if (err) g_error_free(err);

    CoverResult *res = g_new0(CoverResult, 1);
    res->key = job->key;
    res->pixbuf = pix;

    g_free(job->path);
    g_free(job);

    g_main_context_invoke(NULL, cover_decode_done, res);
}

static gboolean cover_exists(const char *path) {
    return path && *path && g_file_test(path, G_FILE_TEST_EXISTS);
}

/* Масштаб отрисовки для виджета: шкала его поверхности, а если виджет ещё не в
 * дереве (создаётся до вставки) — шкала основного монитора. */
static int cover_decode_scale(GtkWidget *widget) {
    GtkNative *native = widget ? gtk_widget_get_native(widget) : NULL;
    if (native) {
        GdkSurface *surface = gtk_native_get_surface(native);
        if (surface) {
            int s = gdk_surface_get_scale_factor(surface);
            if (s >= 1) return s;
        }
    }
    GdkDisplay *display = gdk_display_get_default();
    if (display) {
        GListModel *monitors = gdk_display_get_monitors(display);
        if (monitors && g_list_model_get_n_items(monitors) > 0) {
            GdkMonitor *mon = g_list_model_get_item(monitors, 0);
            int s = mon ? gdk_monitor_get_scale_factor(mon) : 1;
            if (mon) g_object_unref(mon);
            if (s >= 1) return s;
        }
    }
    return 1;
}

/* Подключает асинхронную загрузку обложки (кэш + пул) к готовому GtkPicture. */
static void attach_cover(GtkWidget *pic, const char *cover_path, int size) {
    /* Декодируем под реальный масштаб экрана, а не с фиксированным запасом ×2:
     * на 1× это вчетверо меньше пикселей (и памяти) на ту же картинку. Ключ
     * кэша — путь + размер в пикселях, поэтому разный масштаб даёт разные записи. */
    int target = size * cover_decode_scale(pic);
    if (target < 1) target = 1;

    char *key = g_strdup_printf("%s\x1f%d", cover_path, target);
    /* Ключ храним на самой картинке: при отвязке строки (прокрутка) запрос можно
     * будет снять (см. ui_detach_cover), чтобы не декодировать ушедшие обложки. */
    g_object_set_data_full(G_OBJECT(pic), "cover-key", g_strdup(key), g_free);

    CoverEntry *cached = g_hash_table_lookup(cover_cache, key);
    if (cached) {
        cover_cache_touch(key);
        gtk_picture_set_paintable(GTK_PICTURE(pic), GDK_PAINTABLE(cached->texture));
        g_free(key);
        return;
    }

    GPtrArray *waiters = g_hash_table_lookup(cover_waiters, key);
    if (waiters) {
        g_ptr_array_add(waiters, g_object_ref(pic));
        g_free(key);
        return;
    }

    /* Число одновременно декодируемых обложек ограничивает сам пул (2 потока),
     * а очередь задач состоит из лёгких описаний. Ограничивать её числом нельзя:
     * при быстрой прокрутке по сетке за раз привязываются сотни строк, и всё
     * сверх лимита оставалось без обложки — повторного запроса для уже привязанной
     * строки не будет. Поэтому задачу ставим всегда. */
    waiters = g_ptr_array_new_with_free_func(g_object_unref);
    g_hash_table_insert(cover_waiters, key, waiters); /* забирает владение key */

    CoverDecode *job = g_new0(CoverDecode, 1);
    job->key = g_strdup(key);
    job->path = g_strdup(cover_path);
    job->target = target;
    g_thread_pool_push(cover_pool, job, NULL);

    g_ptr_array_add(waiters, g_object_ref(pic));
}

/* Снимает незавершённый запрос обложки для этой картинки (или виджета-обёртки,
 * внутри которого она лежит). Вызывается при отвязке строки: ушедшую с экрана
 * обложку декодировать не нужно, а её результат не кэшируется. Если по тому же
 * ключу ждут другие ещё видимые строки — они продолжат ждать. */
void ui_detach_cover(GtkWidget *widget) {
    if (!widget) return;

    gpointer key = g_object_get_data(G_OBJECT(widget), "cover-key");
    if (key) {
        GPtrArray *waiters = g_hash_table_lookup(cover_waiters, key);
        if (waiters) {
            for (guint i = 0; i < waiters->len; i++) {
                if (g_ptr_array_index(waiters, i) == widget) {
                    g_ptr_array_remove_index_fast(waiters, i);
                    break;
                }
            }
            if (waiters->len == 0) g_hash_table_remove(cover_waiters, key);
        }
        return; /* картинка — лист, глубже обложек нет */
    }

    for (GtkWidget *c = gtk_widget_get_first_child(widget); c;
         c = gtk_widget_get_next_sibling(c))
        ui_detach_cover(c);
}

void ui_cover_picture_resize(GtkWidget *pic, const char *cover_path, int size) {
    if (!pic || !GTK_IS_PICTURE(pic)) return;
    if (!cover_exists(cover_path)) return;
    if (size < 1) size = 1;

    /* Снимаем возможный незавершённый запрос под старый размер: иначе его
     * результат может прийти позже и подменить актуальную (крупную) текстуру.
     * Затем запрашиваем под новый размер — кэш отдаст готовую текстуру, если она
     * уже декодировалась. */
    ui_detach_cover(pic);
    attach_cover(pic, cover_path, size);
}

/* Круглая обложка: тот же контейнер, но со скруглением до круга; overflow:hidden
 * у кадра обрезает картинку/заглушку по кругу. */
static void ensure_round_cover_css(void) {
    static gboolean loaded = FALSE;
    if (loaded) return;
    loaded = TRUE;

    ui_css_add(".tunes-round-cover { border-radius: 9999px; }");
}

/* Тема рисует у GtkFrame рамку (frame { border: 1px solid }), из-за чего кадр
 * обложки требует на 2px больше запрошенного размера. Внутри контейнера
 * фиксированного размера это ужимает картинку и даёт предупреждения «needs at
 * least …». Гасим рамку: обложка должна занимать ровно size×size. */
static void ensure_cover_frame_css(void) {
    static gboolean loaded = FALSE;
    if (loaded) return;
    loaded = TRUE;

    ui_css_add(".tunes-cover { border: none; padding: 0; }");
}

/* Adwaita задаёт frame { border-radius: 12px }, поэтому у маленьких обложек
 * (очередь, компактный список, плеер-бар) скругление выглядит чрезмерным.
 * Для некруглых обложек подбираем радиус пропорционально размеру (12.5%, но не
 * меньше 4 и не больше 12 px) и регистрируем под него отдельный CSS-класс.
 * Все возможные радиусы (4..12) добавляем в общий провайдер одним заходом, а не
 * отдельным провайдером на каждый — иначе кэш стилей разрастается провайдерами. */
static void ensure_cover_radius_css(void) {
    static gboolean loaded = FALSE;
    if (loaded) return;
    loaded = TRUE;

    GString *rules = g_string_new(NULL);
    for (int radius = 4; radius <= 12; radius++)
        g_string_append_printf(rules,
            ".tunes-cover-r%d { border-radius: %dpx; }", radius, radius);
    ui_css_add(rules->str);
    g_string_free(rules, TRUE);
}

static GtkWidget *create_cover_widget(const char *cover_path, int size, gboolean round) {
    cover_loader_init();
    ensure_cover_frame_css();

    GtkWidget *frame = gtk_frame_new(NULL);
    gtk_widget_add_css_class(frame, "tunes-cover");
    gtk_widget_set_size_request(frame, size, size);
    gtk_widget_set_halign(frame, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(frame, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(frame, FALSE);
    gtk_widget_set_vexpand(frame, FALSE);
    gtk_widget_set_overflow(frame, GTK_OVERFLOW_HIDDEN);
    if (round) {
        ui_make_cover_round(frame);
    } else {
        int radius = CLAMP(size / 8, 4, 12);
        ensure_cover_radius_css();
        char cls[32];
        g_snprintf(cls, sizeof cls, "tunes-cover-r%d", radius);
        gtk_widget_add_css_class(frame, cls);
    }

    if (cover_exists(cover_path)) {
        GtkWidget *pic = gtk_picture_new();
        gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_COVER);
        /* Без can_shrink картинка требует натуральный размер декодированной
         * текстуры и раздувает строку; с ним — ужимается ровно до size. */
        gtk_picture_set_can_shrink(GTK_PICTURE(pic), TRUE);
        gtk_widget_set_size_request(pic, size, size);
        gtk_widget_set_hexpand(pic, FALSE);
        gtk_widget_set_vexpand(pic, FALSE);
        gtk_widget_set_valign(pic, GTK_ALIGN_CENTER);
        gtk_frame_set_child(GTK_FRAME(frame), pic);
        attach_cover(pic, cover_path, size);
        return frame;
    }

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_size_request(box, size, size);
    gtk_widget_set_hexpand(box, FALSE);
    gtk_widget_set_vexpand(box, FALSE);
    gtk_widget_add_css_class(box, "view");

    GtkWidget *icon = gtk_image_new_from_icon_name("media-optical-symbolic");
    gtk_image_set_pixel_size(GTK_IMAGE(icon), size / 2);
    gtk_widget_set_vexpand(icon, TRUE);
    gtk_widget_set_hexpand(icon, TRUE);
    gtk_widget_add_css_class(icon, "dim-label");

    gtk_box_append(GTK_BOX(box), icon);
    gtk_frame_set_child(GTK_FRAME(frame), box);

    return frame;
}

GtkWidget *ui_create_cover_widget(const char *cover_path, int size) {
    return create_cover_widget(cover_path, size, FALSE);
}

void ui_make_cover_round(GtkWidget *widget) {
    if (!widget) return;
    ensure_round_cover_css();
    gtk_widget_add_css_class(widget, "tunes-round-cover");
}

GtkWidget *ui_create_round_cover_widget(const char *cover_path, int size) {
    return create_cover_widget(cover_path, size, TRUE);
}

GtkWidget *ui_create_cover_picture(const char *cover_path, int size) {
    cover_loader_init();

    if (cover_exists(cover_path)) {
        GtkWidget *pic = gtk_picture_new();
        gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_CONTAIN);
        /* Без can_shrink минимум картинки равен размеру декодированной текстуры,
         * и этот минимум протекает в раскладку (например, в минимальную высоту
         * шторки плеера). С ним картинка ужимается до доступного места. */
        gtk_picture_set_can_shrink(GTK_PICTURE(pic), TRUE);
        gtk_widget_set_hexpand(pic, TRUE);
        gtk_widget_set_vexpand(pic, TRUE);
        attach_cover(pic, cover_path, size);
        return pic;
    }

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_hexpand(box, TRUE);
    gtk_widget_set_vexpand(box, TRUE);

    GtkWidget *icon = gtk_image_new_from_icon_name("media-optical-symbolic");
    gtk_image_set_pixel_size(GTK_IMAGE(icon), 128);
    gtk_widget_set_hexpand(icon, TRUE);
    gtk_widget_set_vexpand(icon, TRUE);
    gtk_widget_set_halign(icon, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(icon, GTK_ALIGN_CENTER);
    gtk_widget_add_css_class(icon, "dim-label");

    gtk_box_append(GTK_BOX(box), icon);
    return box;
}

GdkTexture *ui_create_cover_texture(const char *cover_path, int size) {
    if (!cover_path || !*cover_path || !g_file_test(cover_path, G_FILE_TEST_EXISTS)) {
        return NULL;
    }

    /* Декодируем под реальный масштаб экрана (виджета нет — берём основной
     * монитор), чтобы обложка не мылилась на HiDPI. */
    int target = size * cover_decode_scale(NULL);
    if (target < 1) target = 1;

    GError *err = NULL;
    GdkPixbuf *pix = gdk_pixbuf_new_from_file_at_scale(cover_path, target, target, TRUE, &err);
    if (err) g_error_free(err);
    if (!pix) return NULL;

    GdkTexture *texture = pixbuf_to_texture(pix);
    g_object_unref(pix);
    return texture;
}

/* Размывает RGB(A)-пиксели pixbuf коробочным фильтром: два разделимых прохода
 * (по X и по Y) с расширением краёв. radius — в пикселях. Работает на месте.
 * Применяется один раз к мелкой копии обложки, поэтому цена (O(w·h·radius))
 * незаметна, а сам фон в кадре больше не пересчитывается. */
static void box_blur_pixbuf(GdkPixbuf *pix, int radius) {
    if (radius < 1) return;
    int w = gdk_pixbuf_get_width(pix);
    int h = gdk_pixbuf_get_height(pix);
    if (w < 2 || h < 2) return;

    int nch = gdk_pixbuf_get_n_channels(pix);
    if (nch < 3) return; /* полутоновые/индексированные не трогаем */
    int stride = gdk_pixbuf_get_rowstride(pix);
    guchar *data = gdk_pixbuf_get_pixels(pix);

    gsize count = (gsize)w * h;
    double *r = g_new(double, count);
    double *g = g_new(double, count);
    double *b = g_new(double, count);
    double *tr = g_new(double, count);
    double *tg = g_new(double, count);
    double *tb = g_new(double, count);

    for (int y = 0; y < h; y++) {
        const guchar *row = data + (gsize)y * stride;
        for (int x = 0; x < w; x++) {
            const guchar *px = row + (gsize)x * nch;
            gsize i = (gsize)y * w + x;
            r[i] = px[0]; g[i] = px[1]; b[i] = px[2];
        }
    }

    double inv = 1.0 / (2 * radius + 1);
    for (int y = 0; y < h; y++) {
        gsize base = (gsize)y * w;
        for (int x = 0; x < w; x++) {
            double sr = 0, sg = 0, sb = 0;
            for (int k = -radius; k <= radius; k++) {
                int xx = CLAMP(x + k, 0, w - 1);
                gsize i = base + xx;
                sr += r[i]; sg += g[i]; sb += b[i];
            }
            gsize o = base + x;
            tr[o] = sr * inv; tg[o] = sg * inv; tb[o] = sb * inv;
        }
    }
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            double sr = 0, sg = 0, sb = 0;
            for (int k = -radius; k <= radius; k++) {
                int yy = CLAMP(y + k, 0, h - 1);
                gsize i = (gsize)yy * w + x;
                sr += tr[i]; sg += tg[i]; sb += tb[i];
            }
            guchar *px = data + (gsize)y * stride + (gsize)x * nch;
            px[0] = (guchar)CLAMP((int)(sr * inv + 0.5), 0, 255);
            px[1] = (guchar)CLAMP((int)(sg * inv + 0.5), 0, 255);
            px[2] = (guchar)CLAMP((int)(sb * inv + 0.5), 0, 255);
        }
    }

    g_free(r); g_free(g); g_free(b);
    g_free(tr); g_free(tg); g_free(tb);
}

/* Готовит текстуру-фон: мелкая копия обложки, размытая коробочным фильтром.
 * Считается один раз за смену трека; в кадре фон лишь растягивается на видимую
 * область (см. ui_snapshot_cover_backdrop), поэтому прокрутка/перерисовка не
 * размывает всё заново и не тормозит. Растяжение мелкой текстуры линейной
 * интерполяцией дополнительно сглаживает результат, так что даже умеренный
 * радиус даёт сильное размытие на экране. */
GdkTexture *ui_create_blurred_cover_texture(const char *cover_path, int decode_size,
                                            int blur_radius) {
    if (!cover_path || !*cover_path || !g_file_test(cover_path, G_FILE_TEST_EXISTS))
        return NULL;
    if (decode_size < 1) decode_size = 1;

    GError *err = NULL;
    GdkPixbuf *pix = gdk_pixbuf_new_from_file_at_scale(
        cover_path, decode_size, decode_size, TRUE, &err);
    if (err) g_error_free(err);
    if (!pix) return NULL;

    box_blur_pixbuf(pix, blur_radius);
    GdkTexture *texture = pixbuf_to_texture(pix);
    g_object_unref(pix);
    return texture;
}

/* Кэш доминирующего цвета по пути обложки. Расчёт строит гистограмму 40×40 и
 * при каждом открытии страницы альбома выполнялся заново; цвет от темы не
 * зависит (пастельная подстройка делается при отрисовке фона), поэтому храним
 * результат как есть. Ключ — путь обложки, значение — GdkRGBA*. */
static GHashTable *dominant_color_cache;

gboolean ui_cover_dominant_color(const char *cover_path, GdkRGBA *out) {
    if (!cover_path || !*cover_path || !out) return FALSE;

    if (dominant_color_cache) {
        const GdkRGBA *cached = g_hash_table_lookup(dominant_color_cache, cover_path);
        if (cached) {
            *out = *cached;
            return TRUE;
        }
    }

    if (!g_file_test(cover_path, G_FILE_TEST_EXISTS)) return FALSE;

    /* Уменьшаем обложку и собираем гистограмму квантованных цветов. */
    GError *err = NULL;
    GdkPixbuf *pix = gdk_pixbuf_new_from_file_at_scale(cover_path, 40, 40, TRUE, &err);
    if (err) g_error_free(err);
    if (!pix) return FALSE;

    const int width = gdk_pixbuf_get_width(pix);
    const int height = gdk_pixbuf_get_height(pix);
    const int nch = gdk_pixbuf_get_n_channels(pix);
    const int rowstride = gdk_pixbuf_get_rowstride(pix);
    const guchar *pixels = gdk_pixbuf_get_pixels(pix);
    const gboolean has_alpha = gdk_pixbuf_get_has_alpha(pix);

    enum { QB = 8 }; /* 8 уровней на канал → 512 корзин */
    double *weights = g_new0(double, QB * QB * QB);
    double *sum_r = g_new0(double, QB * QB * QB);
    double *sum_g = g_new0(double, QB * QB * QB);
    double *sum_b = g_new0(double, QB * QB * QB);
    double tot_r = 0, tot_g = 0, tot_b = 0, tot_w = 0;

    for (int y = 0; y < height; y++) {
        const guchar *row = pixels + (gsize)y * rowstride;
        for (int x = 0; x < width; x++) {
            const guchar *px = row + (gsize)x * nch;
            if (has_alpha && px[3] < 128) continue;

            const int r = px[0], g = px[1], b = px[2];
            const double mx = MAX(r, MAX(g, b));
            const double mn = MIN(r, MIN(g, b));
            const double v = mx / 255.0;
            const double s = mx > 0 ? (mx - mn) / mx : 0.0;

            /* Отбрасываем почти чёрные пиксели и почти белые серые. */
            if (v < 0.12) continue;
            if (v > 0.96 && s < 0.10) continue;

            /* Насыщенные пиксели важнее для «цвета» обложки. */
            const double weight = 1.0 + 3.0 * s;
            const int idx = ((r >> 5) * QB + (g >> 5)) * QB + (b >> 5);

            weights[idx] += weight;
            sum_r[idx] += r * weight;
            sum_g[idx] += g * weight;
            sum_b[idx] += b * weight;
            tot_r += r; tot_g += g; tot_b += b; tot_w += 1;
        }
    }
    g_object_unref(pix);

    int best = -1;
    double best_weight = 0;
    for (int i = 0; i < QB * QB * QB; i++) {
        if (weights[i] > best_weight) {
            best_weight = weights[i];
            best = i;
        }
    }

    if (best >= 0 && best_weight > 0) {
        out->red   = (sum_r[best] / best_weight) / 255.0;
        out->green = (sum_g[best] / best_weight) / 255.0;
        out->blue  = (sum_b[best] / best_weight) / 255.0;
    } else if (tot_w > 0) {
        out->red   = tot_r / tot_w / 255.0;
        out->green = tot_g / tot_w / 255.0;
        out->blue  = tot_b / tot_w / 255.0;
    } else {
        g_free(weights); g_free(sum_r); g_free(sum_g); g_free(sum_b);
        return FALSE;
    }

    g_free(weights); g_free(sum_r); g_free(sum_g); g_free(sum_b);

    /* Слегка поднимаем насыщенность, чтобы фон был выразительнее. */
    float h = 0, s = 0, v = 0;
    gtk_rgb_to_hsv(out->red, out->green, out->blue, &h, &s, &v);
    if (s > 0.05f && s < 0.45f) s = 0.45f;
    v = CLAMP(v, 0.30f, 0.75f);
    gtk_hsv_to_rgb(h, s, v, &out->red, &out->green, &out->blue);

    out->alpha = 1.0;

    if (!dominant_color_cache) {
        dominant_color_cache =
            g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    }
    GdkRGBA *store = g_new(GdkRGBA, 1);
    *store = *out;
    g_hash_table_replace(dominant_color_cache, g_strdup(cover_path), store);

    return TRUE;
}

void ui_dominant_color_cache_clear(void) {
    if (dominant_color_cache) g_hash_table_remove_all(dominant_color_cache);
}

void ui_pin_tracks_reference(GtkWidget *widget, GPtrArray *tracks) {
    if (!widget || !tracks) return;
    g_object_set_data_full(G_OBJECT(widget), "context-owner",
                           g_ptr_array_ref(tracks), (GDestroyNotify)g_ptr_array_unref);
}

char *ui_format_duration(guint seconds) {
    if (seconds == 0) return g_strdup(_("—"));
    guint h = seconds / 3600;
    guint m = (seconds % 3600) / 60;
    guint s = seconds % 60;
    if (h > 0) return g_strdup_printf("%u:%02u:%02u", h, m, s);
    return g_strdup_printf("%u:%02u", m, s);
}

gint ui_compare_tracks_by_number(gconstpointer a, gconstpointer b) {
    const Track *t1 = *(const Track * const *)a;
    const Track *t2 = *(const Track * const *)b;

    /* Сначала диск, затем номер трека: так треки многодискового альбома идут
     * группами по дискам в правильном порядке. */
    if (t1->disc_number != t2->disc_number) {
        if (t1->disc_number == 0) return 1;
        if (t2->disc_number == 0) return -1;
        return (t1->disc_number < t2->disc_number) ? -1 : 1;
    }
    if (t1->track_number != t2->track_number) {
        if (t1->track_number == 0) return 1;
        if (t2->track_number == 0) return -1;
        return (t1->track_number < t2->track_number) ? -1 : 1;
    }
    return g_utf8_collate(t1->title ? t1->title : "", t2->title ? t2->title : "");
}

/* Индекс «альбом + исполнитель → треки» для ui_collect_album_tracks. Строится
 * один раз на снимок медиатеки: иначе каждое открытие альбома и каждое
 * контекстное меню карточки линейно сканируют всю библиотеку и сортируют
 * результат. Индекс привязан к указателю массива треков; при появлении новой
 * медиатеки окно вызывает ui_album_index_invalidate(). Ведро индекса владеет
 * только массивом, элементы — заимствованные Track*. */
static GHashTable *album_index;        /* "album\x1falbum_artist" -> GPtrArray<Track*> */
static GPtrArray *album_index_source;  /* массив, под который построен индекс */

void ui_caches_shutdown(void) {
    /* Снимаем незавершённую отложенную загрузку CSS, чтобы idle не сработал уже
     * после выхода из главного цикла. */
    if (s_app_css_flush_id) {
        g_source_remove(s_app_css_flush_id);
        s_app_css_flush_id = 0;
    }
    /* Пустой пул отпускает потоки-воркеры; всё, что уже поставлено в очередь,
     * при этом отменяется (пул создан с exclusive=FALSE — задачам не нужно
     * досчитывать результат после закрытия окна). */
    if (cover_pool) {
        g_thread_pool_free(cover_pool, TRUE, TRUE);
        cover_pool = NULL;
    }
    if (cover_waiters) {
        g_hash_table_destroy(cover_waiters);
        cover_waiters = NULL;
    }
    if (cover_lru_nodes) {
        g_hash_table_destroy(cover_lru_nodes);
        cover_lru_nodes = NULL;
    }
    if (cover_lru) {
        g_queue_free(cover_lru);
        cover_lru = NULL;
    }
    if (cover_cache) {
        g_hash_table_destroy(cover_cache);
        cover_cache = NULL;
    }
    cover_cache_bytes = 0;
    cover_cache_count = 0;

    if (dominant_color_cache) {
        g_hash_table_destroy(dominant_color_cache);
        dominant_color_cache = NULL;
    }
    if (s_inset_css) {
        gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
                                                      GTK_STYLE_PROVIDER(s_inset_css));
        g_clear_object(&s_inset_css);
    }
    s_inset_px = -1;
    if (s_app_css) {
        gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
                                                      GTK_STYLE_PROVIDER(s_app_css));
        g_clear_object(&s_app_css);
    }
    if (s_app_css_text) {
        g_string_free(s_app_css_text, TRUE);
        s_app_css_text = NULL;
    }
    ui_album_index_invalidate();
}

void ui_album_index_invalidate(void) {
    if (album_index) {
        g_hash_table_destroy(album_index);
        album_index = NULL;
    }
    album_index_source = NULL;
}

static void album_index_build(GPtrArray *all_tracks) {
    ui_album_index_invalidate();
    album_index_source = all_tracks;
    if (!all_tracks) return;

    album_index = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
                                        (GDestroyNotify)g_ptr_array_unref);
    for (guint i = 0; i < all_tracks->len; i++) {
        Track *t = g_ptr_array_index(all_tracks, i);
        if (!t->album || !*t->album) continue;

        char *key = track_album_key(t->album, t->album_artist);
        GPtrArray *bucket = g_hash_table_lookup(album_index, key);
        if (bucket) {
            g_free(key);
        } else {
            bucket = g_ptr_array_new();
            g_hash_table_insert(album_index, key, bucket);
        }
        g_ptr_array_add(bucket, t);
    }

    GHashTableIter it;
    gpointer k, v;
    g_hash_table_iter_init(&it, album_index);
    while (g_hash_table_iter_next(&it, &k, &v))
        g_ptr_array_sort(v, ui_compare_tracks_by_number);
}

GPtrArray *ui_collect_album_tracks(GPtrArray *all_tracks, const char *album,
                                   const char *album_artist) {
    if (album_index_source != all_tracks) album_index_build(all_tracks);

    if (!album_index) return g_ptr_array_new();

    char *key = track_album_key(album, album_artist);
    GPtrArray *bucket = g_hash_table_lookup(album_index, key);
    g_free(key);

    return bucket ? g_ptr_array_ref(bucket) : g_ptr_array_new();
}

void ui_highlight_playing_in_list(GtkListBox *list, const char *playing_uri) {
    if (!list) return;
    GtkWidget *child = gtk_widget_get_first_child(GTK_WIDGET(list));
    while (child) {
        if (GTK_IS_LIST_BOX_ROW(child)) {
            /* Разделители дисков не являются строками-треками: у них нет
             * данных "track", и их нельзя приводить к AdwActionRow. */
            Track *t = g_object_get_data(G_OBJECT(child), "track");
            if (t) {
                gboolean match = (playing_uri && g_strcmp0(t->uri, playing_uri) == 0);
                ui_set_row_playing(ADW_ACTION_ROW(child), match);
            }
        }
        child = gtk_widget_get_next_sibling(child);
    }
}

/* Зарегистрированный на странице колбэк подсветки (см. ui_set_playing_refresh). */
typedef struct {
    UiPlayingRefreshFn fn;
    gpointer data;
} UiPlayingRefresh;

void ui_highlight_playing_on_page(GtkWidget *page, const char *playing_uri) {
    if (!page) return;
    /* Страница (в т.ч. вложенная) может держать несколько списков-строк; их
     * регистрируют под ключом "playing-listboxes" (GPtrArray<GtkListBox*>). */
    GPtrArray *lists = g_object_get_data(G_OBJECT(page), "playing-listboxes");
    if (lists) {
        for (guint i = 0; i < lists->len; i++) {
            ui_highlight_playing_in_list(g_ptr_array_index(lists, i), playing_uri);
        }
    }
    /* Виртуализированные списки (без GtkListBox) регистрируют колбэк. */
    UiPlayingRefresh *pr = g_object_get_data(G_OBJECT(page), "playing-refresh");
    if (pr && pr->fn) pr->fn(pr->data, playing_uri);
}

void ui_set_playing_refresh(GtkWidget *page, UiPlayingRefreshFn fn, gpointer data) {
    if (!page) return;
    UiPlayingRefresh *pr = g_new0(UiPlayingRefresh, 1);
    pr->fn = fn;
    pr->data = data;
    g_object_set_data_full(G_OBJECT(page), "playing-refresh", pr, g_free);
}

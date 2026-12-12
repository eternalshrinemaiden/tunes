#include "view_queue.h"
#include "view_tracklist.h"
#include <glib/gi18n.h>

/* Фон очереди должен совпадать с фоном её заголовка. Заголовок (titlebar-стиль)
 * прозрачен и показывает фон боковой панели (@sidebar_bg_color), поэтому список
 * тоже делаем прозрачным, чтобы тот же фон был виден — тогда фон и заголовок
 * совпадают в обеих темах. Заодно это не перекрывает тонкий разделитель между
 * очередью и контентом (у .sidebar-pane.end он нарисован inset-тенью). Строки не
 * трогаем, иначе пропадёт подсветка при наведении. */
static void ensure_queue_css(void) {
    static gboolean loaded = FALSE;
    if (loaded) return;
    loaded = TRUE;

    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_string(css,
        ".tunes-queue,"
        ".tunes-queue viewport,"
        ".tunes-queue columnview,"
        ".tunes-queue listview { background: none; }");
    gtk_style_context_add_provider_for_display(gdk_display_get_default(),
                                               GTK_STYLE_PROVIDER(css),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);
}

struct _ViewQueue {
    Player *player;
    GtkWidget *widget;
    ViewTracklist *list;
};

/* Смена порядка применяется в idle: строки будут перестроены при обновлении
 * очереди, и делать это внутри сигнала "drop" небезопасно. */
typedef struct {
    ViewQueue *qv;
    int from;
    int to;
} QueueMoveRequest;

static gboolean perform_queue_move(gpointer data) {
    QueueMoveRequest *req = data;
    player_move_in_queue(req->qv->player, req->from, req->to);
    g_free(req);
    return G_SOURCE_REMOVE;
}

static void on_reorder(ViewTracklist *tl, int from, int to, gpointer user_data) {
    (void)tl;
    ViewQueue *qv = user_data;
    QueueMoveRequest *req = g_new0(QueueMoveRequest, 1);
    req->qv = qv;
    req->from = from;
    req->to = to;
    g_idle_add(perform_queue_move, req);
}

static void on_activate(ViewTracklist *tl, guint position, gpointer user_data) {
    (void)tl;
    ViewQueue *qv = user_data;
    player_play_index(qv->player, (int)position);
}

static void on_clear_queue(GtkButton *btn, gpointer user_data) {
    (void)btn;
    ViewQueue *qv = user_data;
    player_clear_queue(qv->player);
}

ViewQueue *view_queue_new(Player *player, gboolean embedded) {
    ViewQueue *qv = g_new0(ViewQueue, 1);
    qv->player = player;
    ensure_queue_css();

    ViewTracklistConfig cfg = {
        .context = MENU_TRACK_CONTEXT_QUEUE,
        .compact = TRUE, /* в очереди — упрощённый список без столбцов */
        .reorderable = TRUE,
        .on_activate = on_activate,
        .on_reorder = on_reorder,
        .user_data = qv,
    };
    qv->list = view_tracklist_new(player, &cfg);
    gtk_widget_add_css_class(view_tracklist_get_widget(qv->list), "tunes-queue");

    AdwHeaderBar *hb = ADW_HEADER_BAR(adw_header_bar_new());
    adw_header_bar_set_show_start_title_buttons(hb, FALSE);
    adw_header_bar_set_title_widget(hb, GTK_WIDGET(adw_window_title_new(_("Очередь"), NULL)));
    /* Панель стоит у правого края окна, поэтому AdwHeaderBar сам покажет
     * нативную кнопку закрытия окна в конце заголовка. Во встроенной панели
     * (внутри развёрнутого плеера) системные кнопки окна не нужны. */
    if (embedded) {
        adw_header_bar_set_show_end_title_buttons(hb, FALSE);
    }

    GtkWidget *clear_btn = gtk_button_new_from_icon_name("edit-clear-all-symbolic");
    gtk_widget_add_css_class(clear_btn, "flat");
    gtk_widget_set_tooltip_text(clear_btn, _("Очистить очередь"));
    g_signal_connect(clear_btn, "clicked", G_CALLBACK(on_clear_queue), qv);
    adw_header_bar_pack_start(hb, clear_btn);

    AdwToolbarView *tv = ADW_TOOLBAR_VIEW(adw_toolbar_view_new());
    adw_toolbar_view_add_top_bar(tv, GTK_WIDGET(hb));
    adw_toolbar_view_set_content(tv, view_tracklist_get_widget(qv->list));

    qv->widget = GTK_WIDGET(adw_navigation_page_new(GTK_WIDGET(tv), _("Очередь")));
    return qv;
}

GtkWidget *view_queue_get_widget(ViewQueue *qv) {
    return qv->widget;
}

void view_queue_refresh(ViewQueue *qv) {
    /* Инкрементально: пересобираются только изменившиеся строки, прокрутка не
     * сбрасывается. Состав очереди меняется часто (добавление/удаление/перенос). */
    view_tracklist_sync_tracks(qv->list, player_get_queue(qv->player));
    view_tracklist_set_playing_index(qv->list, player_get_current_index(qv->player));
}

void view_queue_update_playing(ViewQueue *qv) {
    view_tracklist_set_playing_index(qv->list, player_get_current_index(qv->player));
}

void view_queue_free(ViewQueue *qv) {
    g_free(qv);
}

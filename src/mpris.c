#include "mpris.h"
#include "track.h"
#include <gio/gio.h>
#include <glib/gi18n.h>
#include <gtk/gtk.h>
#include <math.h>

/* MPRIS 2: org.mpris.MediaPlayer2 (приложение) и
 * org.mpris.MediaPlayer2.Player (управление воспроизведением).
 *
 * Схему D-Bus описываем статически через GDBusNodeInfo. Регистрируем два
 * интерфейса на одном пути /org/mpris/MediaPlayer2: методы root/player идут
 * через method_call (интерфейс различает имя), Properties.Get/GetAll собирает
 * сам GDBus из get_property, а Properties.Set обрабатывает set_property.
 * Так не нужно заводить GObject-свойства и лишний прокси-слой: значения свойств
 * читаются на лету из Player, а изменения рассылаются сигналом PropertiesChanged
 * одним пакетом (трек+статус+громкость+очередь). Позицию в PropertiesChanged не
 * шлём — спецификация требует отдавать её свойством Position (панели опрашивают
 * его сами). Сигнал Seeked рассылает Player при любой перемотке (и по запросу
 * панели, и ползунком в самом плеере) — см. player_seek. */

#define MPRIS_NAME         "org.mpris.MediaPlayer2.tunes"
#define MPRIS_PATH         "/org/mpris/MediaPlayer2"
#define MPRIS_IFACE_ROOT   "org.mpris.MediaPlayer2"
#define MPRIS_IFACE_PLAYER "org.mpris.MediaPlayer2.Player"
#define MPRIS_IFACE_PROPS  "org.freedesktop.DBus.Properties"
#define MPRIS_NO_TRACK     "/org/mpris/MediaPlayer2/TrackList/NoTrack"

static const char MPRIS_XML[] =
    "<node>"
    "  <interface name='org.mpris.MediaPlayer2'>"
    "    <method name='Raise'/>"
    "    <method name='Quit'/>"
    "    <property name='CanQuit' type='b' access='read'/>"
    "    <property name='CanRaise' type='b' access='read'/>"
    "    <property name='HasTrackList' type='b' access='read'/>"
    "    <property name='Identity' type='s' access='read'/>"
    "    <property name='DesktopEntry' type='s' access='read'/>"
    "    <property name='SupportedUriSchemes' type='as' access='read'/>"
    "    <property name='SupportedMimeTypes' type='as' access='read'/>"
    "  </interface>"
    "  <interface name='org.mpris.MediaPlayer2.Player'>"
    "    <method name='Next'/>"
    "    <method name='Previous'/>"
    "    <method name='Pause'/>"
    "    <method name='PlayPause'/>"
    "    <method name='Stop'/>"
    "    <method name='Play'/>"
    "    <method name='Seek'>"
    "      <arg name='Offset' type='x' direction='in'/>"
    "    </method>"
    "    <method name='SetPosition'>"
    "      <arg name='TrackId' type='o' direction='in'/>"
    "      <arg name='Position' type='x' direction='in'/>"
    "    </method>"
    "    <method name='OpenUri'>"
    "      <arg name='Uri' type='s' direction='in'/>"
    "    </method>"
    "    <signal name='Seeked'>"
    "      <arg name='Position' type='x'/>"
    "    </signal>"
    "    <property name='PlaybackStatus' type='s' access='read'/>"
    "    <property name='LoopStatus' type='s' access='readwrite'/>"
    "    <property name='Rate' type='d' access='readwrite'/>"
    "    <property name='Shuffle' type='b' access='readwrite'/>"
    "    <property name='Metadata' type='a{sv}' access='read'/>"
    "    <property name='Volume' type='d' access='readwrite'/>"
    "    <property name='Position' type='x' access='read'/>"
    "    <property name='MinimumRate' type='d' access='read'/>"
    "    <property name='MaximumRate' type='d' access='read'/>"
    "    <property name='CanGoNext' type='b' access='read'/>"
    "    <property name='CanGoPrevious' type='b' access='read'/>"
    "    <property name='CanPlay' type='b' access='read'/>"
    "    <property name='CanPause' type='b' access='read'/>"
    "    <property name='CanSeek' type='b' access='read'/>"
    "    <property name='CanControl' type='b' access='read'/>"
    "  </interface>"
    "</node>";

typedef struct {
    GDBusConnection *conn;
    GDBusNodeInfo *node;
    guint root_reg;     /* регистрация корневого интерфейса */
    guint player_reg;   /* регистрация интерфейса игрока */
    guint owner_id;     /* g_bus_own_name_on_connection (снимается при shutdown) */
    /* Последняя разосланная Metadata: сравнение с ней отсекает лишние
     * PropertiesChanged (ползунок громкости и таймер интерфейса дёргают
     * update() чаще, чем реально что-то меняется). */
    GVariant *last_metadata;
    char *last_status;
    char *last_loop;
    gboolean last_shuffle;
    double last_volume;
    gboolean last_can_next;
    gboolean last_can_prev;
    /* CanPlay/CanPause/CanSeek тоже обязаны рассылаться: панели (в частности
     * GNOME Shell) решают по CanPlay, показывать ли плеер вообще, и узнают об
     * этом только из PropertiesChanged. Без этого плеер, обнаруженный без
     * текущего трека, не появился бы и после начала воспроизведения. */
    gboolean last_can_play;
    gboolean last_can_pause;
    gboolean last_can_seek;
} Mpris;

static Mpris *g_mpris = NULL;

/* ===== значения свойств ===== */

/* MPRIS-идентификатор трека — путь вида /org/svyata/tunes/track/<хеш uri>.
 * Хеш стабилен для одного и того же файла и не содержит символов, недопустимых
 * в object path (сам uri полон «/», «:» и т.п.). */
static char *track_id_for(const Track *t) {
    if (!t || !t->uri || !*t->uri) return NULL;
    guint32 h = g_str_hash(t->uri);
    return g_strdup_printf("/org/svyata/tunes/track/%08x", h);
}

/* Текущий объект метаданных a{sv}. mpris:trackid обязателен всегда (NoTrack,
 * если трека нет), остальные поля — по мере наличия тегов. */
static GVariant *build_metadata(const Track *t) {
    GVariantBuilder b;
    g_variant_builder_init(&b, G_VARIANT_TYPE("a{sv}"));

    if (!t) {
        g_variant_builder_add(&b, "{sv}", "mpris:trackid",
                              g_variant_new_object_path(MPRIS_NO_TRACK));
        return g_variant_builder_end(&b);
    }

    char *track_id = track_id_for(t);
    g_variant_builder_add(&b, "{sv}", "mpris:trackid",
                          g_variant_new_object_path(track_id ? track_id : MPRIS_NO_TRACK));
    g_free(track_id);

    if (t->title && *t->title)
        g_variant_builder_add(&b, "{sv}", "xesam:title", g_variant_new_string(t->title));
    if (t->artist && *t->artist)
        g_variant_builder_add(&b, "{sv}", "xesam:artist",
                              g_variant_new_strv((const char *const[]){ t->artist, NULL }, 1));
    if (t->album && *t->album)
        g_variant_builder_add(&b, "{sv}", "xesam:album", g_variant_new_string(t->album));
    if (t->album_artist && *t->album_artist)
        g_variant_builder_add(&b, "{sv}", "xesam:albumArtist",
                              g_variant_new_strv((const char *const[]){ t->album_artist, NULL }, 1));
    if (t->genre && *t->genre)
        g_variant_builder_add(&b, "{sv}", "xesam:genre",
                              g_variant_new_strv((const char *const[]){ t->genre, NULL }, 1));
    if (t->track_number > 0)
        g_variant_builder_add(&b, "{sv}", "xesam:trackNumber", g_variant_new_int32((gint32)t->track_number));
    if (t->disc_number > 0)
        g_variant_builder_add(&b, "{sv}", "xesam:discNumber", g_variant_new_int32((gint32)t->disc_number));
    if (t->duration > 0)
        g_variant_builder_add(&b, "{sv}", "mpris:length",
                              g_variant_new_int64((gint64)t->duration * G_USEC_PER_SEC));
    if (t->cover_path && *t->cover_path) {
        /* artUrl — всегда URI (file://...), а не путь: панели открывают его
         * напрямую и путь в локальной ФС не понимают. */
        char *cover_uri = g_filename_to_uri(t->cover_path, NULL, NULL);
        if (cover_uri) {
            g_variant_builder_add(&b, "{sv}", "mpris:artUrl", g_variant_new_string(cover_uri));
            g_free(cover_uri);
        }
    }
    return g_variant_builder_end(&b);
}

static const char *playback_status_str(Player *p) {
    if (!player_get_current_track(p)) return "Stopped";
    return player_is_playing(p) ? "Playing" : "Paused";
}

static const char *loop_status_str(Player *p) {
    switch (player_get_repeat(p)) {
        case PLAYER_REPEAT_ONE: return "Track";
        case PLAYER_REPEAT_ALL: return "Playlist";
        case PLAYER_REPEAT_OFF:
        default:                return "None";
    }
}

static gboolean can_go_next(Player *p) {
    GPtrArray *q = player_get_queue(p);
    if (!q || q->len == 0 || !player_get_current_track(p)) return FALSE;
    /* Один трек в очереди: «следующий» осмыслен только при включённом повторе
     * (player_next тогда начнёт его заново). */
    return q->len > 1 || player_get_repeat(p) != PLAYER_REPEAT_OFF;
}

static gboolean can_go_prev(Player *p) {
    return player_get_current_track(p) != NULL;
}

/* ===== чтение свойств ===== */

/* Значение свойства игрока по имени (новая ссылка, transfer full) или NULL,
 * если такого свойства нет (тогда Properties.Get отвечает ошибкой). */
static GVariant *player_prop(Player *p, const char *name) {
    if (g_str_equal(name, "PlaybackStatus"))
        return g_variant_ref_sink(g_variant_new_string(playback_status_str(p)));
    if (g_str_equal(name, "LoopStatus"))
        return g_variant_ref_sink(g_variant_new_string(loop_status_str(p)));
    if (g_str_equal(name, "Rate"))
        return g_variant_ref_sink(g_variant_new_double(1.0));
    if (g_str_equal(name, "Shuffle"))
        return g_variant_ref_sink(g_variant_new_boolean(player_get_shuffle(p)));
    if (g_str_equal(name, "Metadata"))
        return g_variant_ref_sink(build_metadata(player_get_current_track(p)));
    if (g_str_equal(name, "Volume"))
        return g_variant_ref_sink(g_variant_new_double(player_get_volume(p)));
    if (g_str_equal(name, "Position"))
        return g_variant_ref_sink(g_variant_new_int64(player_get_position(p) / 1000)); /* ns -> µs */
    if (g_str_equal(name, "MinimumRate"))
        return g_variant_ref_sink(g_variant_new_double(1.0));
    if (g_str_equal(name, "MaximumRate"))
        return g_variant_ref_sink(g_variant_new_double(1.0));
    if (g_str_equal(name, "CanGoNext"))
        return g_variant_ref_sink(g_variant_new_boolean(can_go_next(p)));
    if (g_str_equal(name, "CanGoPrevious"))
        return g_variant_ref_sink(g_variant_new_boolean(can_go_prev(p)));
    if (g_str_equal(name, "CanPlay") || g_str_equal(name, "CanPause") ||
        g_str_equal(name, "CanSeek"))
        return g_variant_ref_sink(g_variant_new_boolean(player_get_current_track(p) != NULL));
    if (g_str_equal(name, "CanControl"))
        return g_variant_ref_sink(g_variant_new_boolean(TRUE));
    return NULL;
}

static GVariant *root_prop(const char *name) {
    if (g_str_equal(name, "CanQuit"))
        return g_variant_ref_sink(g_variant_new_boolean(TRUE));
    if (g_str_equal(name, "CanRaise"))
        return g_variant_ref_sink(g_variant_new_boolean(TRUE));
    if (g_str_equal(name, "HasTrackList"))
        return g_variant_ref_sink(g_variant_new_boolean(FALSE));
    if (g_str_equal(name, "Identity"))
        return g_variant_ref_sink(g_variant_new_string("Tunes"));
    if (g_str_equal(name, "DesktopEntry"))
        return g_variant_ref_sink(g_variant_new_string("org.svyata.tunes"));
    if (g_str_equal(name, "SupportedUriSchemes")) {
        const char *const schemes[] = { "file", NULL };
        return g_variant_ref_sink(g_variant_new_strv(schemes, -1));
    }
    if (g_str_equal(name, "SupportedMimeTypes")) {
        const char *const mime_types[] = {
            "audio/mpeg", "audio/flac", "audio/ogg", "audio/x-vorbis+ogg",
            "audio/opus", "audio/mp4", "audio/x-m4a", "audio/wav", NULL
        };
        return g_variant_ref_sink(g_variant_new_strv(mime_types, -1));
    }
    return NULL;
}

static GVariant *iface_prop(Player *p, const char *iface, const char *name) {
    if (g_str_equal(iface, MPRIS_IFACE_ROOT)) return root_prop(name);
    if (g_str_equal(iface, MPRIS_IFACE_PLAYER)) return player_prop(p, name);
    return NULL;
}

/* ===== запись свойств (Properties.Set) ===== */

/* Возвращает TRUE, если свойство записываемое и значение принято. Rate
 * принимаем только 1.0: ускорение воспроизведения не поддерживаем, но панели
 * не должны считать плеер сломанным после попытки его выставить. */
static gboolean iface_set(Player *p, const char *iface, const char *prop, GVariant *value,
                          GError **error) {
    if (!g_str_equal(iface, MPRIS_IFACE_PLAYER))
        goto fail;
    if (g_str_equal(prop, "Volume") && g_variant_is_of_type(value, G_VARIANT_TYPE_DOUBLE)) {
        player_set_volume(p, g_variant_get_double(value));
        return TRUE;
    }
    if (g_str_equal(prop, "Shuffle") && g_variant_is_of_type(value, G_VARIANT_TYPE_BOOLEAN)) {
        player_set_shuffle(p, g_variant_get_boolean(value));
        return TRUE;
    }
    if (g_str_equal(prop, "LoopStatus") && g_variant_is_of_type(value, G_VARIANT_TYPE_STRING)) {
        const char *s = g_variant_get_string(value, NULL);
        if (g_str_equal(s, "Track"))
            player_set_repeat(p, PLAYER_REPEAT_ONE);
        else if (g_str_equal(s, "Playlist"))
            player_set_repeat(p, PLAYER_REPEAT_ALL);
        else if (g_str_equal(s, "None"))
            player_set_repeat(p, PLAYER_REPEAT_OFF);
        else
            goto fail;
        return TRUE;
    }
    if (g_str_equal(prop, "Rate") && g_variant_is_of_type(value, G_VARIANT_TYPE_DOUBLE)) {
        if (g_variant_get_double(value) == 1.0) return TRUE;
        goto fail;
    }
fail:
    /* Именно G_DBUS_ERROR: GDBus кодирует известные коды в стандартные имена
     * (org.freedesktop.DBus.Error.InvalidArgs). G_IO_ERROR он не мапит и отдаёт
     * клиенту org.gtk.GDBus.UnmappedGError.* — панели такое не понимают. */
    g_set_error(error, G_DBUS_ERROR, G_DBUS_ERROR_INVALID_ARGS,
                "Property '%s' is not writable or has wrong type", prop ? prop : "?");
    return FALSE;
}

/* ===== PropertiesChanged ===== */

static void emit_properties_changed(Mpris *m, const char *iface, GVariant *changed) {
    if (!m || !m->conn) return;
    if (!changed || g_variant_n_children(changed) == 0) return;
    g_dbus_connection_emit_signal(m->conn, NULL, MPRIS_PATH, MPRIS_IFACE_PROPS,
                                  "PropertiesChanged",
                                  g_variant_new("(s@a{sv}@as)", iface, changed,
                                                g_variant_new("as", NULL)),
                                  NULL);
}

/* Рассылает изменившиеся свойства игрока. Сравнение с последним отправленным
 * состоянием убирает шум (ползунок громкости и таймер интерфейса дёргают
 * update() неоднократно между реальными изменениями). */
static void notify_changed(Mpris *m, Player *p) {
    const char *status = playback_status_str(p);
    const char *loop = loop_status_str(p);
    gboolean shuffle = player_get_shuffle(p);
    double volume = player_get_volume(p);
    Track *t = player_get_current_track(p);
    gboolean can_next = can_go_next(p);
    gboolean can_prev = can_go_prev(p);
    /* Есть текущий трек — значит плеер вообще может играть/паузить/перематывать.
     * У «пустого» плеера все три — false: панели тогда его не показывают. */
    gboolean can_control = t != NULL;

    /* Метаданные могли измениться у того же трека (например, обложка
     * подгрузилась позже), поэтому сравниваем само содержимое, а не только
     * trackid. Sink сразу: g_variant_builder_end отдаёт floating-ссылку, а
     * нам нужна своя (не floating) — иначе её «поглотит» сборка сигнала. */
    GVariant *metadata = g_variant_ref_sink(build_metadata(t));
    gboolean meta_changed = !m->last_metadata ||
                            !g_variant_equal(metadata, m->last_metadata);

    gboolean status_changed = g_strcmp0(m->last_status, status) != 0;
    gboolean loop_changed = g_strcmp0(m->last_loop, loop) != 0;
    gboolean shuffle_changed = m->last_shuffle != shuffle;
    gboolean next_changed = m->last_can_next != can_next;
    gboolean prev_changed = m->last_can_prev != can_prev;
    gboolean play_changed = m->last_can_play != can_control;
    gboolean pause_changed = m->last_can_pause != can_control;
    gboolean seek_changed = m->last_can_seek != can_control;
    /* Громкость: шаг ползунка 0.01, поэтому порог 1e-4 отсекает только шум
     * double, но не реальные движения. */
    gboolean volume_changed = fabs(m->last_volume - volume) > 1e-4;

    if (status_changed || loop_changed || shuffle_changed || meta_changed ||
        next_changed || prev_changed || volume_changed ||
        play_changed || pause_changed || seek_changed) {
        GVariantBuilder b;
        g_variant_builder_init(&b, G_VARIANT_TYPE("a{sv}"));
        if (status_changed)  g_variant_builder_add(&b, "{sv}", "PlaybackStatus", g_variant_new_string(status));
        if (loop_changed)    g_variant_builder_add(&b, "{sv}", "LoopStatus", g_variant_new_string(loop));
        if (shuffle_changed) g_variant_builder_add(&b, "{sv}", "Shuffle", g_variant_new_boolean(shuffle));
        if (meta_changed)    g_variant_builder_add(&b, "{sv}", "Metadata", metadata);
        if (volume_changed)  g_variant_builder_add(&b, "{sv}", "Volume", g_variant_new_double(volume));
        if (next_changed)    g_variant_builder_add(&b, "{sv}", "CanGoNext", g_variant_new_boolean(can_next));
        if (prev_changed)    g_variant_builder_add(&b, "{sv}", "CanGoPrevious", g_variant_new_boolean(can_prev));
        if (play_changed)    g_variant_builder_add(&b, "{sv}", "CanPlay", g_variant_new_boolean(can_control));
        if (pause_changed)   g_variant_builder_add(&b, "{sv}", "CanPause", g_variant_new_boolean(can_control));
        if (seek_changed)    g_variant_builder_add(&b, "{sv}", "CanSeek", g_variant_new_boolean(can_control));
        emit_properties_changed(m, MPRIS_IFACE_PLAYER, g_variant_builder_end(&b));
    }

    if (m->last_metadata) g_variant_unref(m->last_metadata);
    m->last_metadata = metadata;
    g_free(m->last_status);
    m->last_status = g_strdup(status);
    g_free(m->last_loop);
    m->last_loop = g_strdup(loop);
    m->last_shuffle = shuffle;
    m->last_volume = volume;
    m->last_can_next = can_next;
    m->last_can_prev = can_prev;
    m->last_can_play = can_control;
    m->last_can_pause = can_control;
    m->last_can_seek = can_control;
}

/* ===== обработчики вызовов ===== */

static void handle_root_method(const char *method, GDBusMethodInvocation *inv) {
    if (g_str_equal(method, "Raise")) {
        /* Поднимаем окно (как клик по иконке в доке/панели). */
        GApplication *app = g_application_get_default();
        if (app) {
            GList *wins = gtk_application_get_windows(GTK_APPLICATION(app));
            if (wins) gtk_window_present(GTK_WINDOW(wins->data));
        }
        g_dbus_method_invocation_return_value(inv, NULL);
        return;
    }
    if (g_str_equal(method, "Quit")) {
        GApplication *app = g_application_get_default();
        if (app) g_action_group_activate_action(G_ACTION_GROUP(app), "quit", NULL);
        g_dbus_method_invocation_return_value(inv, NULL);
        return;
    }
    g_dbus_method_invocation_return_dbus_error(inv, "org.freedesktop.DBus.Error.UnknownMethod",
                                               "Unknown method");
}

static void handle_player_method(Player *p, const char *method,
                                 GVariant *params, GDBusMethodInvocation *inv) {
    if (g_str_equal(method, "Play")) {
        media_controls_dispatch(MEDIA_CMD_PLAY, 0);
        g_dbus_method_invocation_return_value(inv, NULL);
        return;
    }
    if (g_str_equal(method, "Pause")) {
        media_controls_dispatch(MEDIA_CMD_PAUSE, 0);
        g_dbus_method_invocation_return_value(inv, NULL);
        return;
    }
    if (g_str_equal(method, "PlayPause")) {
        media_controls_dispatch(MEDIA_CMD_TOGGLE, 0);
        g_dbus_method_invocation_return_value(inv, NULL);
        return;
    }
    if (g_str_equal(method, "Stop")) {
        media_controls_dispatch(MEDIA_CMD_STOP, 0);
        g_dbus_method_invocation_return_value(inv, NULL);
        return;
    }
    if (g_str_equal(method, "Next")) {
        media_controls_dispatch(MEDIA_CMD_NEXT, 0);
        g_dbus_method_invocation_return_value(inv, NULL);
        return;
    }
    if (g_str_equal(method, "Previous")) {
        media_controls_dispatch(MEDIA_CMD_PREV, 0);
        g_dbus_method_invocation_return_value(inv, NULL);
        return;
    }
    if (g_str_equal(method, "Seek")) {
        gint64 offset = 0;
        g_variant_get(params, "(x)", &offset);
        /* Seek в MPRIS — относительный сдвиг в микросекундах. */
        gint64 target = player_get_position(p) / 1000 + offset;
        if (target < 0) target = 0;
        gint64 dur = (gint64)player_get_duration(p) / 1000;
        if (dur > 0 && target > dur) target = dur;
        /* Seeked разошлёт сам Player (player_seek -> media_controls_position_changed),
         * чтобы не задваивать сигнал. */
        media_controls_dispatch(MEDIA_CMD_SEEK, target);
        g_dbus_method_invocation_return_value(inv, NULL);
        return;
    }
    if (g_str_equal(method, "SetPosition")) {
        const char *track_id = NULL;
        gint64 position = 0;
        g_variant_get(params, "(&ox)", &track_id, &position);
        Track *t = player_get_current_track(p);
        char *cur_id = track_id_for(t);
        gboolean same = cur_id && g_strcmp0(cur_id, track_id) == 0;
        g_free(cur_id);
        if (!same || position < 0) {
            /* Спецификация: SetPosition для не-текущего трека игнорируется
             * без ошибки (и отрицательная позиция тоже не ошибка). */
            g_dbus_method_invocation_return_value(inv, NULL);
            return;
        }
        /* Seeked разошлёт Player (см. Seek выше): не задваиваем. */
        media_controls_dispatch(MEDIA_CMD_SEEK, position);
        g_dbus_method_invocation_return_value(inv, NULL);
        return;
    }
    if (g_str_equal(method, "OpenUri")) {
        /* Произвольные URI плеер не открывает (медиатека берётся только из
         * папок). Отвечаем ошибкой, чтобы панельные апплеты это поняли. */
        g_dbus_method_invocation_return_dbus_error(inv, "org.freedesktop.DBus.Error.NotSupported",
                                                   "OpenUri is not supported");
        return;
    }
    g_dbus_method_invocation_return_dbus_error(inv, "org.freedesktop.DBus.Error.UnknownMethod",
                                               "Unknown method");
}

static void on_method_call(GDBusConnection *conn, const char *sender, const char *object_path,
                           const char *interface_name, const char *method_name,
                           GVariant *parameters, GDBusMethodInvocation *invocation,
                           gpointer user_data) {
    (void)conn; (void)sender; (void)object_path; (void)user_data;
    Player *p = media_controls_player();

    if (!interface_name) {
        g_dbus_method_invocation_return_dbus_error(invocation,
                                                   "org.freedesktop.DBus.Error.UnknownInterface",
                                                   "Unknown interface");
        return;
    }
    if (g_str_equal(interface_name, MPRIS_IFACE_ROOT)) {
        handle_root_method(method_name, invocation);
        return;
    }
    if (g_str_equal(interface_name, MPRIS_IFACE_PLAYER)) {
        handle_player_method(p, method_name, parameters, invocation);
        return;
    }
    g_dbus_method_invocation_return_dbus_error(invocation,
                                               "org.freedesktop.DBus.Error.UnknownInterface",
                                               "Unknown interface");
}

static GVariant *on_get_property(GDBusConnection *conn, const char *sender, const char *object_path,
                                 const char *interface_name, const char *property_name,
                                 GError **error, gpointer user_data) {
    (void)conn; (void)sender; (void)object_path; (void)user_data;
    Player *p = media_controls_player();
    GVariant *v = iface_prop(p, interface_name, property_name);
    if (!v)
        g_set_error(error, G_DBUS_ERROR, G_DBUS_ERROR_INVALID_ARGS,
                    "No such property '%s'", property_name);
    return v;
}

/* Properties.Set через vtable: проверяем интерфейс/тип и отвечаем ошибкой для
 * не-записываемых свойств (Rate и т.п.). */
static gboolean on_set_property(GDBusConnection *conn, const char *sender,
                                const char *object_path, const char *interface_name,
                                const char *property_name, GVariant *value,
                                GError **error, gpointer user_data) {
    (void)conn; (void)sender; (void)object_path; (void)user_data;
    Player *p = media_controls_player();
    return iface_set(p, interface_name, property_name, value, error);
}

/* ===== регистрация ===== */

/* vtable общий для root и player: у интерфейсов свои списки методов/свойств,
 * поэтому реальные вызовы различаются по имени интерфейса в обработчике. */
static const GDBusInterfaceVTable vtable = {
    .method_call  = on_method_call,
    .get_property = on_get_property,
    .set_property = on_set_property,
};

static void on_bus_acquired(GDBusConnection *conn, const char *name, gpointer user_data) {
    (void)name;
    Mpris *m = user_data;
    /* Соединение запоминаем только здесь: до получения имени рассылать
     * PropertiesChanged бессмысленно (клиенты ещё не знают о плеере), а так
     * первое же обновление после регистрации отдаёт полное состояние. */
    m->conn = conn;

    GDBusNodeInfo *node = m->node;
    if (!node) return;

    GDBusInterfaceInfo *root_iface =
        g_dbus_node_info_lookup_interface(node, MPRIS_IFACE_ROOT);
    GDBusInterfaceInfo *player_iface =
        g_dbus_node_info_lookup_interface(node, MPRIS_IFACE_PLAYER);

    /* Регистрируем оба интерфейса на одном пути /org/mpris/MediaPlayer2:
     * клиенты различают их по имени интерфейса. */
    GError *err = NULL;
    m->root_reg = g_dbus_connection_register_object(conn, MPRIS_PATH, root_iface,
                                                    &vtable, m, NULL, &err);
    if (err) {
        g_debug("MPRIS: %s не зарегистрирован: %s", MPRIS_IFACE_ROOT, err->message);
        g_clear_error(&err);
    }
    m->player_reg = g_dbus_connection_register_object(conn, MPRIS_PATH, player_iface,
                                                      &vtable, m, NULL, &err);
    if (err) {
        g_debug("MPRIS: %s не зарегистрирован: %s", MPRIS_IFACE_PLAYER, err->message);
        g_clear_error(&err);
    }

    /* Начальные «последние» значения делаем заведомо несовпадающими с
     * реальными: тогда media_controls_update разошлёт актуальное состояние
     * (актуально, если трек восстановлен из сессии до появления шины). */
    media_controls_update();
}

static void on_name_lost(GDBusConnection *conn, const char *name, gpointer user_data) {
    (void)conn; (void)name; (void)user_data;
}

void mpris_init(Player *player) {
    (void)player;
    if (g_mpris) return;

    GError *err = NULL;
    GDBusConnection *conn = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &err);
    if (!conn) {
        /* Без сессионной шины (ssh, консоль) MPRIS недоступен — штатная
         * ситуация, плеер работает дальше. */
        g_debug("MPRIS: сессионная шина недоступна (%s)", err ? err->message : "unknown");
        g_clear_error(&err);
        return;
    }
    Mpris *m = g_new0(Mpris, 1);
    m->node = g_dbus_node_info_new_for_xml(MPRIS_XML, NULL);
    if (!m->node) {
        g_free(m);
        return;
    }
    /* Проверили, что шина есть; саму ссылку не храним: соединение от
     * g_bus_get_sync — синглтон GIO, им владеет библиотека (и держать его до
     * регистрации имени незачем). */
    /* Заведомо «ничего не отправляли»: первый update разошлёт всё состояние. */
    m->last_status = g_strdup("");
    m->last_loop = g_strdup("");
    m->last_volume = -1.0;
    g_mpris = m;

    /* Имя владеем асинхронно: медленная шина не должна блокировать старт. */
    m->owner_id = g_bus_own_name(G_BUS_TYPE_SESSION, MPRIS_NAME,
                                 G_BUS_NAME_OWNER_FLAGS_NONE,
                                 on_bus_acquired, NULL, on_name_lost, m, NULL);
}

void mpris_position_changed(gint64 position_us) {
    if (!g_mpris || !g_mpris->conn) return;
    if (position_us < 0) position_us = 0;
    g_dbus_connection_emit_signal(g_mpris->conn, NULL, MPRIS_PATH, MPRIS_IFACE_PLAYER,
                                  "Seeked", g_variant_new("(x)", position_us), NULL);
}

void mpris_update(void) {
    if (!g_mpris || !g_mpris->conn) return;
    Player *p = media_controls_player();
    if (!p) return;
    notify_changed(g_mpris, p);
}

void mpris_shutdown(void) {
    if (!g_mpris) return;
    Mpris *m = g_mpris;
    g_mpris = NULL;

    if (m->owner_id) g_bus_unown_name(m->owner_id);
    if (m->conn) {
        if (m->root_reg) g_dbus_connection_unregister_object(m->conn, m->root_reg);
        if (m->player_reg) g_dbus_connection_unregister_object(m->conn, m->player_reg);
    }
    /* Соединение от g_bus_get_sync — общий синглтон GIO, не закрываем. */
    if (m->node) g_dbus_node_info_unref(m->node);
    if (m->last_metadata) g_variant_unref(m->last_metadata);
    g_free(m->last_status);
    g_free(m->last_loop);
    g_free(m);
}

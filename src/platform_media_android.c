/* ВНИМАНИЕ: файл пока НЕ подключён к сборке (см. комментарий про системные
 * медиа-контролы в meson.build): бэкенд MediaSession написан, но не проверен на
 * устройстве, и требует Java-хелпера org.tunes.MediaControls (ещё не написан).
 * Чтобы включить — добавить файл в sources для host_machine 'android' и
 * раскомментировать ветку platform_media_* в src/media_controls.c. */
#include "platform_media.h"
#include "platform_media_android.h"
#include "track.h"

/* Android: уведомление с управлением воспроизведением (MediaSession +
 * MediaStyle-уведомление). Java-хелпер MediaControls рисует уведомление и
 * переводит нажатия кнопок в команды, которые вызывает обратно в native
 * (Java_org_tunes_MediaControls_onNativeCommand). Здесь — только данные:
 * уведомление перерисовывается при смене трека/статуса, как и на десктопе.
 *
 * Собирается только под __ANDROID__. JavaVM и класс получаем в своём
 * JNI_OnLoad? Нет: JNI_OnLoad уже определён в android_permissions.c (один на
 * библиотеку), поэтому VM и класс MediaControls ищем лениво при первом update
 * через JNI_GetCreatedJavaVMs (вызывать из нативного потока после загрузки). */
#ifdef __ANDROID__

#include <jni.h>
#include <glib/gi18n.h>

#include "track.h"

static JavaVM *g_vm = NULL;
static jclass g_media_class = NULL;
static jmethodID g_update_mid = NULL;
static jmethodID g_clear_mid = NULL;

static char *g_last_track_id = NULL;
static int g_last_state = -1;

static JNIEnv *get_env(void) {
    if (!g_vm) return NULL;
    JNIEnv *env = NULL;
    jint rc = (*g_vm)->GetEnv(g_vm, (void **)&env, JNI_VERSION_1_6);
    if (rc == JNI_EDETACHED) {
        if ((*g_vm)->AttachCurrentThread(g_vm, &env, NULL) != JNI_OK) return NULL;
    } else if (rc != JNI_OK) {
        return NULL;
    }
    return env;
}

/* Ленивая привязка к Java-хелперу: VM берём у уже созданной JVM (её создал
 * GTK-Android), класс — через загрузчик классов приложения (FindClass в
 * нативном потоке не видит app-классов, поэтому ищем через
 * ActivityThread.currentActivityThread().getApplication().getClassLoader()). */
static gboolean resolve_java(void) {
    if (g_media_class) return TRUE;
    if (!g_vm) {
        jsize n = 0;
        JNI_GetCreatedJavaVMs(&g_vm, 1, &n);
        if (!g_vm || n == 0) return FALSE;
    }
    JNIEnv *env = get_env();
    if (!env) return FALSE;

    jclass cls = (*env)->FindClass(env, "org/tunes/MediaControls");
    if (!cls || (*env)->ExceptionCheck(env)) {
        if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
        return FALSE;
    }
    g_media_class = (jclass)(*env)->NewGlobalRef(env, cls);
    (*env)->DeleteLocalRef(env, cls);
    g_update_mid = (*env)->GetStaticMethodID(env, g_media_class, "update",
        "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;JJI)V");
    g_clear_mid = (*env)->GetStaticMethodID(env, g_media_class, "clear", "()V");
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        return FALSE;
    }
    return g_update_mid != NULL && g_clear_mid != NULL;
}

static jstring to_java(JNIEnv *env, const char *s) {
    if (!s || !*s) return NULL;
    return (*env)->NewStringUTF(env, s);
}

void platform_media_init(Player *player) {
    (void)player;
    /* Привязка к Java — лениво в первом update (после старта GTK-Android). */
}

void platform_media_update(void) {
    if (!resolve_java()) return;
    Player *p = media_controls_player();
    if (!p) return;
    Track *t = player_get_current_track(p);
    if (!t) {
        platform_media_shutdown();
        return;
    }

    int state = player_is_playing(p) ? 2 : 1;
    const char *tid = t->uri ? t->uri : t->title;
    if (g_strcmp0(g_last_track_id, tid) == 0 && g_last_state == state) return;
    g_free(g_last_track_id);
    g_last_track_id = g_strdup(tid);
    g_last_state = state;

    JNIEnv *env = get_env();
    if (!env) return;

    jstring j_title = to_java(env, t->title);
    jstring j_artist = to_java(env, t->artist);
    jstring j_album = to_java(env, t->album);
    jstring j_cover = NULL;
    if (t->cover_path && *t->cover_path) {
        char *uri = g_filename_to_uri(t->cover_path, NULL, NULL);
        if (uri) {
            j_cover = to_java(env, uri);
            g_free(uri);
        }
    }
    gint64 duration_ms = (gint64)t->duration * 1000;
    gint64 position_ms = player_get_position(p) / 1000; /* ns -> ms */

    (*env)->CallStaticVoidMethod(env, g_media_class, g_update_mid,
                                 j_title, j_artist, j_album, j_cover,
                                 (jlong)duration_ms, (jlong)position_ms, (jint)state);
    if (j_title) (*env)->DeleteLocalRef(env, j_title);
    if (j_artist) (*env)->DeleteLocalRef(env, j_artist);
    if (j_album) (*env)->DeleteLocalRef(env, j_album);
    if (j_cover) (*env)->DeleteLocalRef(env, j_cover);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
}

void platform_media_shutdown(void) {
    if (!g_media_class || !g_clear_mid) return;
    if (!g_last_track_id && g_last_state < 0) return;
    JNIEnv *env = get_env();
    if (!env) return;
    (*env)->CallStaticVoidMethod(env, g_media_class, g_clear_mid);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    g_clear_pointer(&g_last_track_id, g_free);
    g_last_state = -1;
}

typedef struct {
    MediaCommand cmd;
    gint64 target;
} PendingCmd;

static gboolean pending_cmd_idle(gpointer data) {
    PendingCmd *pc = data;
    media_controls_dispatch(pc->cmd, pc->target);
    g_free(pc);
    return G_SOURCE_REMOVE;
}

/* Точка входа для Java: нажатия кнопок уведомления/MediaSession приходят
 * сюда из MediaControls.java. Команду перебрасываем в главный цикл GLib через
 * g_idle_add: Player трогается только там. */
JNIEXPORT void JNICALL
Java_org_tunes_MediaControls_onNativeCommand(JNIEnv *env, jclass cls, jint command, jlong target) {
    (void)env; (void)cls;
    PendingCmd *pc = g_new0(PendingCmd, 1);
    pc->cmd = (MediaCommand)command;
    pc->target = (gint64)target;
    g_idle_add_full(G_PRIORITY_DEFAULT, pending_cmd_idle, pc, g_free);
}

#else
/* Файл не должен попадать в сборку на других платформах (её выбирает
 * meson.build); заглушка — лишь страховка от ошибки линковки. */
void platform_media_init(Player *player) { (void)player; }
void platform_media_update(void) {}
void platform_media_shutdown(void) {}
#endif

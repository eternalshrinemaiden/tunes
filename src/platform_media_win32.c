/* ВНИМАНИЕ: файл пока НЕ подключён к сборке (см. комментарий про системные
 * медиа-контролы в meson.build): бэкенд SMTC написан, но не проверен на живой
 * Windows. Чтобы включить — добавить файл в sources для host_machine 'windows'
 * и раскомментировать ветку platform_media_* в src/media_controls.c. */
#include "platform_media_win32.h"

/* Реализация C-обёртки SMTC. Включаем ABI-заголовок Windows SDK в C-режиме
 * (COBJMACROS даёт C-макросы вызова методов через lpVtbl). Все структуры и
 * макросы — из windows.media.h. */
#ifdef G_OS_WIN32

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define COBJMACROS
#include <windows.h>
#include <objbase.h>
#include <roapi.h>
#include <systemmediatransportcontrolsinterop.h>
#include <windows.media.h>

typedef __x_ABI_CWindows_CMedia_CISystemMediaTransportControls SmtcIface;
typedef __x_ABI_CWindows_CMedia_CISystemMediaTransportControlsButtonPressedEventArgs ArgsIface;
typedef __x_ABI_CWindows_CMedia_CISystemMediaTransportControlsDisplayUpdater UpdaterIface;
typedef __x_ABI_CWindows_CMedia_CIMusicDisplayProperties MusicIface;
typedef __x_ABI_CWindows_CMedia_CIMusicDisplayProperties2 MusicIface2;

IUnknown *tunes_smtc_create_for_window(HWND hwnd) {
    if (!hwnd) return NULL;

    /* Фабрика SystemMediaTransportControlsInterop (имя активируемое —
     * Windows.Media.SystemMediaTransportControls). */
    static const wchar_t cls[] = L"Windows.Media.SystemMediaTransportControls";
    HSTRING class_name = NULL;
    if (FAILED(WindowsCreateString(cls, (UINT32)(sizeof(cls) / sizeof(cls[0]) - 1), &class_name)))
        return NULL;

    ISystemMediaTransportControlsInterop *interop = NULL;
    HRESULT hr = RoGetActivationFactory(class_name, &IID_ISystemMediaTransportControlsInterop,
                                        (void **)&interop);
    WindowsDeleteString(class_name);
    if (FAILED(hr) || !interop) return NULL;

    SmtcIface *smtc = NULL;
    hr = ISystemMediaTransportControlsInterop_GetForWindow(
        interop, hwnd, &IID___x_ABI_CWindows_CMedia_CISystemMediaTransportControls,
        (void **)&smtc);
    ISystemMediaTransportControlsInterop_Release(interop);
    if (FAILED(hr) || !smtc) return NULL;
    return (IUnknown *)smtc;
}

void tunes_smtc_release(IUnknown *smtc) {
    if (smtc) IUnknown_Release(smtc);
}

void tunes_smtc_set_enabled(IUnknown *smtc, gboolean enabled) {
    if (!smtc) return;
    __x_ABI_CWindows_CMedia_CISystemMediaTransportControls_put_IsEnabled(
        (SmtcIface *)smtc, enabled ? TRUE : FALSE);
}

void tunes_smtc_set_buttons(IUnknown *smtc, gboolean play, gboolean pause,
                            gboolean next, gboolean prev, gboolean stop) {
    if (!smtc) return;
    SmtcIface *s = (SmtcIface *)smtc;
    __x_ABI_CWindows_CMedia_CISystemMediaTransportControls_put_IsPlayEnabled(s, play ? TRUE : FALSE);
    __x_ABI_CWindows_CMedia_CISystemMediaTransportControls_put_IsPauseEnabled(s, pause ? TRUE : FALSE);
    __x_ABI_CWindows_CMedia_CISystemMediaTransportControls_put_IsNextEnabled(s, next ? TRUE : FALSE);
    __x_ABI_CWindows_CMedia_CISystemMediaTransportControls_put_IsPreviousEnabled(s, prev ? TRUE : FALSE);
    __x_ABI_CWindows_CMedia_CISystemMediaTransportControls_put_IsStopEnabled(s, stop ? TRUE : FALSE);
}

void tunes_smtc_set_status(IUnknown *smtc, int status) {
    if (!smtc) return;
    __x_ABI_CWindows_CMedia_CISystemMediaTransportControls_put_PlaybackStatus(
        (SmtcIface *)smtc, (enum __x_ABI_CWindows_CMedia_CMediaPlaybackStatus)status);
}

void tunes_smtc_set_metadata(IUnknown *smtc, const wchar_t *title, const wchar_t *artist,
                             const wchar_t *album_artist, const wchar_t *album) {
    if (!smtc) return;
    SmtcIface *s = (SmtcIface *)smtc;
    UpdaterIface *upd = NULL;
    if (FAILED(__x_ABI_CWindows_CMedia_CISystemMediaTransportControls_get_DisplayUpdater(s, &upd)) || !upd)
        return;

    __x_ABI_CWindows_CMedia_CISystemMediaTransportControlsDisplayUpdater_put_Type(
        upd, (enum __x_ABI_CWindows_CMedia_CMediaPlaybackType)1); /* Music */

    MusicIface *music = NULL;
    if (SUCCEEDED(__x_ABI_CWindows_CMedia_CISystemMediaTransportControlsDisplayUpdater_get_MusicProperties(upd, &music)) && music) {
        HSTRING hs;
        if (title && *title && SUCCEEDED(WindowsCreateString(title, (UINT32)wcslen(title), &hs))) {
            __x_ABI_CWindows_CMedia_CIMusicDisplayProperties_put_Title(music, hs);
            WindowsDeleteString(hs);
        }
        if (artist && *artist && SUCCEEDED(WindowsCreateString(artist, (UINT32)wcslen(artist), &hs))) {
            __x_ABI_CWindows_CMedia_CIMusicDisplayProperties_put_Artist(music, hs);
            WindowsDeleteString(hs);
        }
        if (album_artist && *album_artist && SUCCEEDED(WindowsCreateString(album_artist, (UINT32)wcslen(album_artist), &hs))) {
            __x_ABI_CWindows_CMedia_CIMusicDisplayProperties_put_AlbumArtist(music, hs);
            WindowsDeleteString(hs);
        }
        /* AlbumTitle — в MusicDisplayProperties2 (обновлённый интерфейс);
         * запрашиваем его через QueryInterface, старый остаётся для
         * Title/Artist/AlbumArtist. */
        MusicIface2 *music2 = NULL;
        if (SUCCEEDED(__x_ABI_CWindows_CMedia_CIMusicDisplayProperties_QueryInterface(
                music, &IID___x_ABI_CWindows_CMedia_CIMusicDisplayProperties2, (void **)&music2)) && music2) {
            if (album && *album && SUCCEEDED(WindowsCreateString(album, (UINT32)wcslen(album), &hs))) {
                __x_ABI_CWindows_CMedia_CIMusicDisplayProperties2_put_AlbumTitle(music2, hs);
                WindowsDeleteString(hs);
            }
            __x_ABI_CWindows_CMedia_CIMusicDisplayProperties2_Release(music2);
        }
        __x_ABI_CWindows_CMedia_CIMusicDisplayProperties_Release(music);
    }
    __x_ABI_CWindows_CMedia_CISystemMediaTransportControlsDisplayUpdater_Update(upd);
    __x_ABI_CWindows_CMedia_CISystemMediaTransportControlsDisplayUpdater_Release(upd);
}

void tunes_smtc_clear_metadata(IUnknown *smtc) {
    if (!smtc) return;
    UpdaterIface *upd = NULL;
    if (FAILED(__x_ABI_CWindows_CMedia_CISystemMediaTransportControls_get_DisplayUpdater(
                   (SmtcIface *)smtc, &upd)) || !upd)
        return;
    __x_ABI_CWindows_CMedia_CISystemMediaTransportControlsDisplayUpdater_ClearAll(upd);
    __x_ABI_CWindows_CMedia_CISystemMediaTransportControlsDisplayUpdater_Update(upd);
    __x_ABI_CWindows_CMedia_CISystemMediaTransportControlsDisplayUpdater_Release(upd);
}

TunesSmtcToken tunes_smtc_subscribe_buttons(IUnknown *smtc, void *handler) {
    if (!smtc) return -1;
    EventRegistrationToken tok = {0};
    /* handler — объект-реализация __FITypedEventHandler_2_...; в C её vtable
     * совпадает с (IUnknown + Invoke). WinRT запрашивает у handler IUnknown и
     * вызывает Invoke. */
    HRESULT hr = __x_ABI_CWindows_CMedia_CISystemMediaTransportControls_add_ButtonPressed(
        (SmtcIface *)smtc,
        (__FITypedEventHandler_2_Windows__CMedia__CSystemMediaTransportControls_Windows__CMedia__CSystemMediaTransportControlsButtonPressedEventArgs *)handler,
        &tok);
    if (FAILED(hr)) return -1;
    return (TunesSmtcToken)tok.value;
}

void tunes_smtc_unsubscribe_buttons(IUnknown *smtc, TunesSmtcToken token) {
    if (!smtc || token < 0) return;
    EventRegistrationToken tok;
    tok.value = (INT64)token;
    __x_ABI_CWindows_CMedia_CISystemMediaTransportControls_remove_ButtonPressed((SmtcIface *)smtc, tok);
}

int tunes_smtc_button_from_args(void *args) {
    if (!args) return -1;
    enum __x_ABI_CWindows_CMedia_CSystemMediaTransportControlsButton b =
        __x_ABI_CWindows_CMedia_CSystemMediaTransportControlsButton_Play;
    if (FAILED(__x_ABI_CWindows_CMedia_CISystemMediaTransportControlsButtonPressedEventArgs_get_Button(
                   (ArgsIface *)args, &b)))
        return -1;
    return (int)b;
}

#endif /* G_OS_WIN32 */

#else
/* Файл не должен попадать в сборку на других платформах (её выбирает
 * meson.build); заглушка — лишь страховка от ошибки линковки. */
void platform_media_init(Player *player) { (void)player; }
void platform_media_update(void) {}
void platform_media_shutdown(void) {}
#endif

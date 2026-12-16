/* ВНИМАНИЕ: задел для Windows (SMTC); к сборке пока не подключён. */
#pragma once

/* C-обёртка над WinRT SMTC (SystemMediaTransportControls). Вся работа с
 * заголовками Windows SDK и COM-интерфейсами живёт в platform_media_win32.c;
 * интерфейс намеренно узкий и не зависит от Player, чтобы platform_media.c
 * мог использовать и Windows, и Android одинаково. Собирается только под
 * G_OS_WIN32. */
#ifdef G_OS_WIN32

#include <windows.h>
#include <glib.h>

/* Создаёт SMTC для окна (HWND). Возвращает указатель на интерфейс
 * ISystemMediaTransportControls (S_OK) или NULL при недоступности (старая
 * Windows, нет WinRT). Удерживает собственную ссылку — освобождать
 * tunes_smtc_release(). */
IUnknown *tunes_smtc_create_for_window(HWND hwnd);
void tunes_smtc_release(IUnknown *smtc);

/* Включить/выключить контроллер и доступные кнопки. */
void tunes_smtc_set_enabled(IUnknown *smtc, gboolean enabled);
void tunes_smtc_set_buttons(IUnknown *smtc, gboolean play, gboolean pause,
                            gboolean next, gboolean prev, gboolean stop);
/* 0=Closed, 1=Changing, 2=Stopped, 3=Playing, 4=Paused (MediaPlaybackStatus). */
void tunes_smtc_set_status(IUnknown *smtc, int status);
void tunes_smtc_set_metadata(IUnknown *smtc, const wchar_t *title, const wchar_t *artist,
                             const wchar_t *album_artist, const wchar_t *album);
void tunes_smtc_clear_metadata(IUnknown *smtc);

/* Подписка на нажатия кнопок: handler — объект-реализация
 * ITypedEventHandler<SMTC*, ButtonPressedEventArgs*> (три метода IUnknown +
 * Invoke с сигнатурой (void*, void*)). Возвращает токен; -1 при ошибке. */
typedef gint64 TunesSmtcToken;
TunesSmtcToken tunes_smtc_subscribe_buttons(IUnknown *smtc, void *handler);
void tunes_smtc_unsubscribe_buttons(IUnknown *smtc, TunesSmtcToken token);

/* Номер кнопки из ButtonPressedEventArgs (enum SystemMediaTransportControlsButton):
 * 0=Play, 1=Pause, 2=Stop, 6=Next, 7=Previous; -1, если не разобрать. */
int tunes_smtc_button_from_args(void *args);

#endif /* G_OS_WIN32 */

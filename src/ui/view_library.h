#pragma once
#include "player.h"
#include "menu_viewcontrols.h"
#include <adwaita.h>

typedef struct _ViewLibrary ViewLibrary;

ViewLibrary *view_library_new(Player *player, AdwOverlaySplitView *split_view);
void         view_library_attach_to_stack(ViewLibrary *lv, GtkStack *stack);
void         view_library_set_tracks(ViewLibrary *lv, GPtrArray *tracks);
/* Отмечает раздел активным и наполняет его медиатекой при первом показе
 * (ленивая загрузка: скрытые вкладки не строят карточки до открытия). Окно
 * вызывает это при переключении раздела. */
void         view_library_activate_section(ViewLibrary *lv, const char *page_id);
/* Перестраивает только группировку по исполнителям (после смены настроек
 * tag-splitting), не трогая остальные списки. */
void         view_library_regroup_artists(ViewLibrary *lv, GPtrArray *tracks);
/* Перестраивает только группировку по жанрам. */
void         view_library_regroup_genres(ViewLibrary *lv, GPtrArray *tracks);
/* Делает жанр активным фильтром на вкладке «Жанры» (раздел переключается окном). */
void         view_library_select_genre(ViewLibrary *lv, const char *genre);
void         view_library_refresh_playing(ViewLibrary *lv);
/* Открывает страницу альбома (пункт меню «Открыть альбом») в заданном разделе,
 * чтобы не переключать вкладку: section — имя видимого раздела content_stack. */
void         view_library_open_album(ViewLibrary *lv, const char *section,
                                      const char *album, const char *album_artist);
/* Открывает страницу исполнителя (пункт меню «Перейти к исполнителю» и ссылка в
 * шапке альбома) в заданном разделе, не переключая вкладку: section — имя
 * видимого раздела content_stack. */
void         view_library_open_artist(ViewLibrary *lv, const char *section,
                                      const char *artist);
/* Элементы управления видом браузера альбомов (размер элементов, сортировка). */
MenuViewcontrols *view_library_get_menu_viewcontrols(ViewLibrary *lv);
void         view_library_free(ViewLibrary *lv);

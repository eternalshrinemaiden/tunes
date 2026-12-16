#pragma once
#include "player.h"
#include "track.h"
#include "menu_track.h"
#include "menu_viewcontrols.h"
#include <adwaita.h>

/* Виртуализированный список треков на GtkColumnView.
 *
 * На больших медиатеках (тысячи треков) построение строк на каждый трек
 * (GtkListBox + AdwActionRow) съедало память и подтормаживало интерфейс.
 * GtkColumnView создаёт строки только для видимой области и переиспользует их при
 * прокрутке, а модель хранит лишь лёгкие обёртки над треками (сами Track
 * остаются общими и принадлежат источнику — список лишь держит ссылку на массив).
 *
 * Есть два режима оформления:
 *  - подробный (по умолчанию): столбцы «Название» (обложка + название),
 *    «Исполнитель», «Альбом», «Длительность» и столбец с кнопками лайка и меню.
 *    Заголовки столбцов дают сортировку по клику;
 *  - компактный (compact): одна колонка без заголовка — обложка, название и
 *    исполнитель в две строки, длительность и те же кнопки. Используется в
 *    панели очереди. */
typedef struct _ViewTracklist ViewTracklist;

typedef struct {
    MenuTrackContext context;      /* контекст для меню трека (см. MenuTrackContext) */
    gboolean compact;          /* компактный режим без столбцов (очередь) */
    gboolean reorderable;      /* включить перетаскивание для смены порядка */
    MenuViewcontrols *controls;    /* общий вид (зум/сортировка), может быть NULL */
    gboolean bottom_inset;     /* список сам является страницей: резервировать место
                                * под нижним плеер-баром (см. ui_add_bottom_inset) */

    /* Активация строки. Если не задан — запускается весь список как очередь в
     * порядке, который виден пользователю, с выбранного трека
     * (player_set_queue_and_play). position — позиция в списке. */
    void (*on_activate)(ViewTracklist *tl, guint position, gpointer user_data);
    /* Смена порядка (вызывается только при reorderable): from/to — индексы списка. */
    void (*on_reorder)(ViewTracklist *tl, int from, int to, gpointer user_data);
    gpointer user_data;
} ViewTracklistConfig;

ViewTracklist *view_tracklist_new(Player *player, const ViewTracklistConfig *config);

GtkWidget *view_tracklist_get_widget(ViewTracklist *tl);

/* Задаёт показываемые треки. Массив заимствуется (его элементы — общие Track);
 * список удерживает ссылку на массив, чтобы подстраницы не держали висячие
 * указатели после пересканирования. NULL очищает список. */
void view_tracklist_set_tracks(ViewTracklist *tl, GPtrArray *tracks);

/* Инкрементальная синхронизация: как set_tracks, но пересобирает только
 * изменившиеся строки (общий префикс/суффикс переиспользуются), поэтому не
 * сбрасывает прокрутку и не пересоздаёт весь список. Используется очередью,
 * где состав меняется часто. */
void view_tracklist_sync_tracks(ViewTracklist *tl, GPtrArray *tracks);

/* Подсвечивает играющий трек по uri (NULL — снять подсветку). Обновляет только
 * изменившиеся строки, а не весь список. */
void view_tracklist_set_playing_uri(ViewTracklist *tl, const char *uri);

/* То же по индексу в списке: нужно для очереди, где один и тот же трек может
 * встречаться несколько раз. */
void view_tracklist_set_playing_index(ViewTracklist *tl, int index);

/* Применяет текущее состояние панели управления видом (размер элементов и
 * сортировку). Вызывается разделом при изменении MenuViewcontrols. */
void view_tracklist_refresh(ViewTracklist *tl);

/* Число треков в видимом (с учётом сортировки) порядке. */
guint view_tracklist_get_visible_count(ViewTracklist *tl);

/* Запускает весь список как очередь в видимом порядке, начиная с позиции.
 * Та же логика, что и при активации строки по умолчанию; вынесена, чтобы
 * разделы могли дополнительно подготовить плеер (например, включить
 * перемешивание) перед запуском. */
void view_tracklist_play_position(ViewTracklist *tl, guint position);

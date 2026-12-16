#pragma once
#include "player.h"
#include "menu_track.h"
#include <adwaita.h>

/* Обёртка вокруг одного дочернего виджета, которая не задаёт минимальную ширину
 * содержимого (натуральную ширину сохраняет). Нужна, чтобы AdwBottomSheet не
 * требовал ширины больше, чем есть в окне: боковые панели внутри содержимого
 * складывают свои минимумы, и на узком окне шторка упирается в предел. */
GtkWidget *ui_create_min_width_bin(GtkWidget *child);

/* Обёртка, жёстко задающая квадратный размер size×size: обложки (GtkFrame +
 * GtkPicture) наследуют натуральный размер текстуры, поэтому в обычном
 * контейнере квадрат превращается в прямоугольник, а круглый аватар — в овал. */
GtkWidget *ui_create_fixed_size_bin(GtkWidget *child, int size);

/* Кладёт страницу в стек навигации, ограничивая глубину истории. Каждая
 * страница альбома/исполнителя держит полноценное дерево виджетов и свою
 * текстуру обложки, а AdwNavigationView хранит все пройденные страницы до
 * возврата к корню. При долгом блуждании по медиатеке это даёт сотни мегабайт,
 * поэтому давние подстраницы вытесняются, а корень и несколько последних
 * остаются — «Назад» продолжает работать в пределах истории. */
void ui_navigation_push_limited(AdwNavigationView *nav, AdwNavigationPage *page);

/* ================= общие дизайн-токены =================
 * Загружает единый CSS-провайдер с именованными цветами (@tunes_favorite,
 * @tunes_viewer_bg) и утилитарными классами (hover карточек, рамка играющего,
 * цвет «эквалайзера»). Вызывается из мест, которые на эти токены опираются;
 * повторный вызов безвреден. */
void       ui_theme_init(void);

/* Дописывает CSS-правила в единый провайдер приложения (создаётся при первом
 * вызове). Используется вместо собственного GtkCssProvider на модуль: лишние
 * провайдеры дисплея удорожают пересчёт стилей (GTK перебирает их все). */
void       ui_css_add(const char *css);

/* ================= отступ под нижним плеер-баром =================
 * Резервирует место под нижним баром AdwBottomSheet внутри прокрутки: навешивает
 * на содержимое «страничного» скролла класс .tunes-bottom-inset, которому
 * ui_set_bottom_inset() задаёт padding-bottom. Вешать на содержимое прокрутки
 * (ребёнка GtkScrolledWindow), а не на сам скролл, и только на скроллы, чей низ
 * доходит до нижнего края окна (вложенные горизонтальные полки — не трогать). */
void       ui_add_bottom_inset(GtkWidget *content);

/* Задаёт величину отступа под баром (высота бара из bottom-bar-height). Значение
 * глобальное: применяется ко всем виджетам с классом .tunes-bottom-inset. */
void       ui_set_bottom_inset(int px);

/* Анимированный индикатор воспроизведения («эквалайзер»): три столбика,
 * колеблющиеся по синусоиде. Анимация идёт только пока виджет виден (map/unmap)
 * и только пока трек играет (см. ui_set_playing_state), цвет берётся из
 * CSS-класса .tunes-equalizer (@accent_color). */
GtkWidget *ui_create_equalizer(void);

/* Обновляет глобальное состояние воспроизведения: при FALSE эквалайзеры
 * замирают (трек на паузе). Вызывается из обработчика изменений плеера. */
void       ui_set_playing_state(gboolean playing);

/* Обёртка над ребёнком, плавно увеличивающая его при наведении курсора (масштаб
 * рисуется только в snapshot, раскладка не меняется). Для интерактивной обложки. */
GtkWidget *ui_create_hover_scale(GtkWidget *child);

/* Регистрирует оверлей окна, в который кладётся слой просмотра обложки. */
void       ui_set_cover_viewer_host(GtkOverlay *host);

/* Открывает обложку крупно поверх содержимого окна (без затемнения и подписи);
 * окно слоя подстраивается под пропорции обложки. Закрывается кликом по области
 * вокруг обложки или клавишей Esc (клик по самой обложке ничего не делает). */
void       ui_cover_viewer_present(GtkWindow *parent, const char *cover_path,
                                   const char *title, const char *subtitle);

/* Общий приём «не задавать минимальную ширину»: измеряет ребёнка и обнуляет
 * минимальную ширину по горизонтали (натуральную сохраняет). Используется
 * обёртками, которые не должны раздувать минимум AdwBottomSheet. */
void       ui_measure_min_width(GtkWidget *child, GtkOrientation orientation, int for_size,
                                int *minimum, int *natural,
                                int *minimum_baseline, int *natural_baseline);

/* Строка навигации для боковой панели: иконка + подпись. page_id сохраняется в
 * данных строки и используется при переключении раздела. */
GtkWidget *ui_create_sidebar_row(const char *page_id, const char *title, const char *icon_name);

/* Содержимое строки боковой панели (иконка + подпись) без самой строки:
 * используется и для навигационных строк, и для кнопки создания плейлиста. */
GtkWidget *ui_create_sidebar_row_content(const char *title, const char *icon_name);

/* Подзаголовок раздела боковой панели («Медиатека», «Треки», «Плейлисты»).
 * Строка не выбирается и не активируется; suffix (может быть NULL) добавляется
 * справа — так у подзаголовка «Плейлисты» живёт кнопка создания. */
GtkWidget *ui_create_sidebar_section_header(const char *title, GtkWidget *suffix);
void       ui_set_row_playing(AdwActionRow *row, gboolean is_playing);

GtkWidget *ui_create_content_header(AdwOverlaySplitView *split_view);

/* Заголовок раздела в контентной шапке: «Название · N». Создаёт AdwWindowTitle,
 * ставит его заголовком шапки и возвращает виджет титула для последующих
 * обновлений счётчика (см. ui_content_header_set_count). */
GtkWidget *ui_content_header_title(GtkWidget *header_bar, const char *title);

/* Обновляет заголовок счётчиком элементов: count == 0 — только название. */
void       ui_content_header_set_count(GtkWidget *title_widget, const char *title,
                                       guint count);

/* Связанная группа «Воспроизвести» (акцентная иконка) + «Перемешать»
 * (переключатель): визуально единый split-button. Возвращает контейнер для
 * шапки; указатели на обе кнопки отдаются через out-параметры (любой может быть
 * NULL), чтобы вызывающий подключил свои обработчики. */
GtkWidget *ui_create_play_shuffle_group(GtkWidget **out_play_btn,
                                        GtkWidget **out_shuffle_btn);
GtkWidget *ui_create_cover_widget(const char *cover_path, int size);
/* То же, но с обрезкой по кругу (обложки исполнителей). */
GtkWidget *ui_create_round_cover_widget(const char *cover_path, int size);
/* Вешает на произвольный контейнер с обложкой стиль круглой обрезки. */
void       ui_make_cover_round(GtkWidget *widget);

/* Обложка, заполняющая выделенное место (для полноэкранного плеера):
 * GtkPicture с сохранением пропорций, растягивается по ширине/высоте. */
GtkWidget *ui_create_cover_picture(const char *cover_path, int size);

/* Перезапрашивает обложку для уже созданного ui_create_cover_picture под новый
 * размер (CSS-пиксели). Нужно развёрнутому плееру: его обложка масштабируется
 * вместе с окном, и фиксированного размера декодирования недостаточно — иначе на
 * большом окне картинка растягивается и мылится. */
void       ui_cover_picture_resize(GtkWidget *pic, const char *cover_path, int size);

/* Снимает незавершённый асинхронный запрос обложки при отвязке строки (прокрутка
 * унесла её с экрана): такая обложка не декодируется и не кэшируется. Принимает
 * как саму картинку, так и виджет-обёртку вокруг неё. */
void ui_detach_cover(GtkWidget *widget);

/* Синхронно декодирует уменьшенную обложку в текстуру (для размытого фона).
 * Возвращает NULL, если обложки нет или её не удалось прочитать. */
GdkTexture *ui_create_cover_texture(const char *cover_path, int size);

/* Готовит текстуру-фон для размытого фона окна и бара: декодирует обложку в
 * decode_size и размывает коробочным фильтром радиусом blur_radius (в пикселях
 * ТЕКСТУРЫ; при растяжении до экрана масштабируется). Размытие считается здесь
 * ОДИН РАЗ (за смену трека), поэтому отрисовка в кадре не размывает заново и не
 * тормозит при прокрутке. Возвращает NULL, если обложку не прочитать. */
GdkTexture *ui_create_blurred_cover_texture(const char *cover_path, int decode_size,
                                            int blur_radius);

/* Рисует готовую обложку-фон «cover»-масштабом на площади width×height (заполняет
 * её, обрезая края), поверх кладёт затемнение (тёмная тема) или подсветку
 * (светлая). Общий приём для фона окна и фона плеера. */
void ui_snapshot_cover_backdrop(GtkSnapshot *snapshot, GdkTexture *texture,
                                int width, int height,
                                double dark_scrim, double light_scrim);

/* ================= размытый фон окна =================
 * Контейнер рисует под своим содержимым растянутую размытую обложку играющего
 * трека (с затемнением/подсветкой под текущую тему), чтобы она служила фоном
 * всего окна. Содержимое кладётся одним ребёнком; минимумы ребёнка сохраняются. */
GtkWidget *ui_create_blur_backdrop(GtkWidget *child);

/* Задаёт обложку размытого фона (путь к файлу или NULL). Повторный вызов с тем
 * же путём ничего не делает. */
void ui_blur_backdrop_set_cover(GtkWidget *backdrop, const char *cover_path);

/* Включает/выключает отрисовку размытого фона. */
void ui_blur_backdrop_set_enabled(GtkWidget *backdrop, gboolean enabled);

/* Включает/выключает «акриловый» вид окна: пока включён, к окну привязан
 * CSS-класс, делающий поверхности (списки, боковые панели, шапки, карточки,
 * диалоги и меню) полупрозрачными, чтобы размытый фон просвечивал сквозь них.
 * Без размытого фона класс нужно снять, иначе поверхности станут «дырявыми». */
void ui_window_blur_apply(GtkWidget *window, gboolean enabled);

/* Доминирующий цвет обложки (для цветного фона страницы альбома). Возвращает
 * FALSE, если обложку не удалось прочитать. Результат кэшируется по пути
 * обложки; кэш сбрасывает ui_dominant_color_cache_clear(). */
gboolean   ui_cover_dominant_color(const char *cover_path, GdkRGBA *out);

/* Сбрасывает кэш доминирующего цвета обложек (см. ui_cover_dominant_color).
 * Вызывается при смене снимка медиатеки, чтобы кэш не накапливал обложки
 * удалённых/изменённых альбомов. */
void       ui_dominant_color_cache_clear(void);

/* Длительность трека «М:СС» или «Ч:ММ:СС»; «—» для неизвестной (0). Возвращает
 * новую строку (g_free). Общий формат для строк списков и страницы альбома,
 * чтобы один трек везде показывался одинаково. */
char      *ui_format_duration(guint seconds);

/* Удерживает ссылку на исходный массив треков, пока жив виджет (список подстраницы).
 * Иначе после пересканирования библиотеки подстраница остаётся с висячими указателями. */
void       ui_pin_tracks_reference(GtkWidget *widget, GPtrArray *tracks);

gint       ui_compare_tracks_by_number(gconstpointer a, gconstpointer b);

/* Треки одного альбома (совпадение album и album_artist) в порядке номеров.
 * Возвращает GPtrArray заимствованных Track* (владеет только массивом; вызывающий
 * освобождает через g_ptr_array_unref). Общая точка для страницы альбома и меню
 * карточки, чтобы набор треков не расходился. Набор берётся из индекса
 * «альбом→треки», который строится один раз на снимок медиатеки; после
 * обновления медиатеки вызовите ui_album_index_invalidate(). */
GPtrArray *ui_collect_album_tracks(GPtrArray *all_tracks, const char *album,
                                   const char *album_artist);

/* Сбрасывает индекс «альбом→треки» (см. ui_collect_album_tracks). Вызывается
 * при смене снимка медиатеки, чтобы индекс не показывал устаревший состав. */
void       ui_album_index_invalidate(void);

/* Освобождает глобальные кэши UI (обложки, доминирующий цвет, индекс альбомов).
 * Вызывается при закрытии окна/завершении приложения, чтобы состояние не
 * оставалось висеть до выхода процесса. */
void       ui_caches_shutdown(void);

/* Размер обложки-миниатюры слева от названия трека в строке списка. */
#define UI_ROW_COVER_SIZE 32

void       ui_highlight_playing_in_list(GtkListBox *list, const char *playing_uri);

/* Обновляет подсветку в списках, зарегистрированных на странице под ключом
 * "playing-listboxes" (GPtrArray<GtkListBox*>), и вызывает зарегистрированный
 * обработчик ui_set_playing_refresh(). Используется разделами, которые
 * открывают страницы альбома/исполнителя внутри своего стека навигации. */
void       ui_highlight_playing_on_page(GtkWidget *page, const char *playing_uri);

/* Колбэк обновления подсветки для страницы, у которой нет GtkListBox-списков
 * (например, виртуализированная дискография). data — заимствованный указатель,
 * живёт вместе со страницей. */
typedef void (*UiPlayingRefreshFn)(gpointer data, const char *playing_uri);

/* Регистрирует на странице колбэк подсветки играющего трека, вызываемый из
 * ui_highlight_playing_on_page(). Заменяет "playing-listboxes" для списков, не
 * являющихся GtkListBox. */
void       ui_set_playing_refresh(GtkWidget *page, UiPlayingRefreshFn fn, gpointer data);

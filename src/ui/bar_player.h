#pragma once
#include "player.h"
#include <adwaita.h>

typedef struct _BarPlayer BarPlayer;

typedef enum {
    BAR_PLAYER_VARIANT_BAR,        /* нижний бар: 3 колонки (широко) / компакт (узко) */
    BAR_PLAYER_VARIANT_FULLSCREEN, /* полноэкранный «сейчас играет»: большая обложка */
} BarPlayerVariant;

BarPlayer *bar_player_new(Player *player, BarPlayerVariant variant);
GtkWidget *bar_player_get_widget(BarPlayer *pb);
/* Кнопка-переключатель очереди (правее ползунка громкости). В баре управляет
 * боковой панелью окна, в развёрнутом плеере — встроенной панелью очереди. */
GtkWidget *bar_player_get_queue_button(BarPlayer *pb);
/* Закрывает встроенную панель очереди развёрнутого плеера. */
void       bar_player_close_queue(BarPlayer *pb);
/* Включает/выключает размытый фон на основе обложки (нижний бар и шторка). */
void       bar_player_set_blur_enabled(BarPlayer *pb, gboolean enabled);
void       bar_player_refresh(BarPlayer *pb);
void       bar_player_free(BarPlayer *pb);

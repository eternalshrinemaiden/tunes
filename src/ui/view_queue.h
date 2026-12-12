#pragma once
#include "player.h"
#include <adwaita.h>

typedef struct _ViewQueue ViewQueue;

ViewQueue *view_queue_new(Player *player, gboolean embedded);
GtkWidget *view_queue_get_widget(ViewQueue *qv);
/* Полная перестройка строк очереди (состав изменился). */
void       view_queue_refresh(ViewQueue *qv);
/* Точечное обновление индикатора играющего трека (состав не менялся). */
void       view_queue_update_playing(ViewQueue *qv);
void       view_queue_free(ViewQueue *qv);
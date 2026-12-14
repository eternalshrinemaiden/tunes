#pragma once
#include <adwaita.h>

/* Категория, к которой относится изменение настроек. */
typedef enum {
    DIALOG_SETTINGS_CATEGORY_ARTISTS,
    DIALOG_SETTINGS_CATEGORY_GENRES,
    DIALOG_SETTINGS_CATEGORY_FOLDERS,
    DIALOG_SETTINGS_CATEGORY_APPEARANCE
} DialogSettingsCategory;

/* Обратный вызов при изменении настроек. Вызывается после сохранения с
 * указанием изменившейся категории, чтобы вызывающая сторона перестроила
 * соответствующий вид (для смены папок — пересканировала медиатеку). */
typedef void (*DialogSettingsChangedCallback)(DialogSettingsCategory category, gpointer user_data);

/* Открывает окно настроек, привязанное к parent. */
void dialog_settings_present(GtkWindow *parent,
                             DialogSettingsChangedCallback on_changed,
                             gpointer user_data);

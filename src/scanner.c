#include "scanner.h"
#include "cache.h"
#include "settings.h"
#include "track.h"
#include <glib/gi18n.h>
#include <glib/gstdio.h>
#include <gst/gst.h>
#include <gst/pbutils/pbutils.h>

gboolean scanner_is_audio_file(const char *filename) {
    static const char *extensions[] = {
        ".mp3", ".flac", ".ogg", ".opus", ".oga",
        ".m4a", ".m4b", ".aac", ".wav", ".aiff",
        ".aif", ".wma", ".ape", ".wv", ".mka",
        NULL
    };

    char *lower = g_ascii_strdown(filename, -1);
    gboolean result = FALSE;
    for (int i = 0; extensions[i] != NULL; i++) {
        if (g_str_has_suffix(lower, extensions[i])) {
            result = TRUE;
            break;
        }
    }
    g_free(lower);
    return result;
}

/* Паспорт файла (mtime и размер) — по нему кэш решает, нужно ли перечитывать
 * теги. Ошибка stat трактуется как «файл изменился». */
static gboolean stat_file(const char *path, gint64 *mtime, guint64 *size) {
    GFile *file = g_file_new_for_path(path);
    GFileInfo *info = g_file_query_info(file,
        G_FILE_ATTRIBUTE_TIME_MODIFIED "," G_FILE_ATTRIBUTE_STANDARD_SIZE,
        G_FILE_QUERY_INFO_NONE, NULL, NULL);
    g_object_unref(file);
    if (!info) return FALSE;

    if (mtime) *mtime = (gint64)g_file_info_get_attribute_uint64(
        info, G_FILE_ATTRIBUTE_TIME_MODIFIED);
    if (size) *size = g_file_info_get_size(info);
    g_object_unref(info);
    return TRUE;
}

/* Каталог извлечённых обложек. Лежит в каталоге ДАННЫХ, а не кэша: извлечение
 * стоит чтения тегов всех файлов, а системные уборщики чистят ~/.cache и иначе
 * удаляют картинки, оставляя library.cache на них ссылаться (и медиатека надолго
 * остаётся без обложек). */
static char *cover_dir_path(void) {
    return g_build_filename(g_get_user_data_dir(), "tunes", "covers", NULL);
}

/* Извлечение встроенной обложки из GstTagList и сохранение в кэш. Файл обложки
 * именуется хешем содержимого картинки: обложка принадлежит треку (а не альбому),
 * поэтому разные треки одного альбома могут иметь разные обложки. Одинаковые
 * изображения при этом делят один файл. */
static char *extract_and_cache_cover(const GstTagList *tags) {
    if (!tags) return NULL;

    GstSample *sample = NULL;
    if (!gst_tag_list_get_sample(tags, GST_TAG_IMAGE, &sample)) {
        gst_tag_list_get_sample(tags, GST_TAG_PREVIEW_IMAGE, &sample);
    }
    if (!sample) return NULL;

    GstBuffer *buf = gst_sample_get_buffer(sample);
    GstMapInfo map;
    if (!buf || !gst_buffer_map(buf, &map, GST_MAP_READ)) {
        gst_sample_unref(sample);
        return NULL;
    }

    char *hash = g_compute_checksum_for_data(G_CHECKSUM_SHA256, map.data, map.size);
    /* Файлы дедуплицируются по хешу содержимого: одинаковая картинка у разных
     * треков переиспользует один и тот же файл. */
    char *dir = cover_dir_path();
    g_mkdir_with_parents(dir, 0755);
    char *filepath = g_strdup_printf("%s/%s.img", dir, hash);
    g_free(dir);
    g_free(hash);

    /* Если такая же картинка уже извлечена — переиспользуем файл. */
    if (!g_file_test(filepath, G_FILE_TEST_EXISTS)) {
        g_file_set_contents(filepath, (const char *)map.data, map.size, NULL);
    }

    gst_buffer_unmap(buf, &map);
    gst_sample_unref(sample);
    return filepath;
}

/* Одинаковые картинки дают один и тот же путь, поэтому запись одного и того же
 * файла из нескольких потоков нужно сериализовать. */
static GMutex g_cover_mutex;

static char *extract_and_cache_cover_locked(const GstTagList *tags) {
    g_mutex_lock(&g_cover_mutex);
    char *result = extract_and_cache_cover(tags);
    g_mutex_unlock(&g_cover_mutex);
    return result;
}

/* Имена файлов обложек рядом с треком, в порядке приоритета (нижний регистр). */
static const char *const external_cover_names[] = {
    "cover.jpg", "cover.jpeg", "cover.png",
    "folder.jpg", "folder.jpeg", "folder.png",
    "front.jpg", "front.jpeg", "front.png",
    "album.jpg", "album.jpeg", "album.png",
    "albumart.jpg", "albumart.png",
    NULL
};

/* Ищет файл обложки рядом с треком (cover/folder/front и т.п.), когда встроенной
 * картинки нет. Возвращает путь к найденному файлу (g_free) или NULL. Сравнение
 * имён регистронезависимое: каталог может лежать на ФС без учёта регистра. */
static char *find_external_cover(const char *filepath) {
    char *dir_path = g_path_get_dirname(filepath);
    GDir *d = g_dir_open(dir_path, 0, NULL);
    if (!d) {
        g_free(dir_path);
        return NULL;
    }

    /* Собираем имена каталога в нижнем регистре -> исходное имя. */
    GHashTable *present = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    const char *name;
    while ((name = g_dir_read_name(d)) != NULL) {
        char *lower = g_ascii_strdown(name, -1);
        if (!g_hash_table_contains(present, lower))
            g_hash_table_insert(present, lower, g_strdup(name));
        else
            g_free(lower);
    }
    g_dir_close(d);

    char *result = NULL;
    for (int i = 0; external_cover_names[i] != NULL && !result; i++) {
        const char *actual = g_hash_table_lookup(present, external_cover_names[i]);
        if (actual) {
            char *full = g_build_filename(dir_path, actual, NULL);
            if (g_file_test(full, G_FILE_TEST_IS_REGULAR))
                result = full;
            else
                g_free(full);
        }
    }

    g_hash_table_destroy(present);
    g_free(dir_path);
    return result;
}

/* Удаляет из каталога обложек файлы, на которые больше не ссылается ни один трек
 * медиатеки (удалили альбом, сменили обложку и т.п.). Обложки дедуплицируются по
 * хешу содержимого, поэтому один файл может делить несколько треков: собираем
 * множество всех используемых путей и удаляем всё остальное.
 *
 * Вызывается из фонового потока скана (файловый ввод-вывод вне главного) и
 * только когда медиатека непустая: если скан не нашёл ни одного файла (папка
 * временно недоступна, внешний диск не смонтирован), удалять обложки нельзя —
 * треки вернутся при следующем скане, а картинки были бы потеряны. */
static void prune_unused_covers(void) {
    GPtrArray *tracks = cache_snapshot_tracks();
    if (tracks->len == 0) { g_ptr_array_unref(tracks); return; }

    GHashTable *used = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    for (guint i = 0; i < tracks->len; i++) {
        Track *t = g_ptr_array_index(tracks, i);
        if (t->cover_path && *t->cover_path)
            g_hash_table_add(used, g_strdup(t->cover_path));
    }
    g_ptr_array_unref(tracks);

    char *dir = cover_dir_path();
    GDir *d = g_dir_open(dir, 0, NULL);
    if (d) {
        const char *name;
        while ((name = g_dir_read_name(d)) != NULL) {
            char *full = g_build_filename(dir, name, NULL);
            /* Удаляем только обычные файлы и только неиспользуемые. */
            if (!g_hash_table_contains(used, full) &&
                g_file_test(full, G_FILE_TEST_IS_REGULAR))
                g_remove(full);
            g_free(full);
        }
        g_dir_close(d);
    }
    g_hash_table_destroy(used);
    g_free(dir);
}

/* Извлекает числовой префикс из значения вида "2" или "2/10". */
static guint parse_uint_prefix(const char *value) {
    if (!value) return 0;
    while (*value && !g_ascii_isdigit(*value)) value++;
    guint n = 0;
    while (g_ascii_isdigit(*value)) {
        n = n * 10 + (guint)(*value - '0');
        value++;
    }
    return n;
}

/* Возвращает значение текстового поля (например DISCNUMBER или DISCSUBTITLE)
 * среди Vorbis-комментариев блока (little-endian длины) либо NULL. */
static char *vorbis_field_value(const guchar *data, gsize len, const char *field) {
    if (len < 4) return NULL;

    guint32 vendor_len = data[0] | (data[1] << 8) | (data[2] << 16) | ((guint32)data[3] << 24);
    /* Считаем в 64 битах: vendor_len приходит из файла и иначе может
     * переполнить 4 + vendor_len и обойти проверку границ. */
    if ((guint64)vendor_len + 4 > len) return NULL;
    gsize pos = 4 + (gsize)vendor_len;
    if (pos + 4 > len) return NULL;

    guint32 count = data[pos] | (data[pos+1] << 8) | (data[pos+2] << 16) | ((guint32)data[pos+3] << 24);
    pos += 4;

    gsize flen = strlen(field);
    for (guint32 i = 0; i < count; i++) {
        if (pos + 4 > len) break;
        guint32 clen = data[pos] | (data[pos+1] << 8) | (data[pos+2] << 16) | ((guint32)data[pos+3] << 24);
        pos += 4;
        if (pos + clen > len) break;

        const gchar *comment = (const gchar *)data + pos;
        if (clen > flen + 1 &&
            g_ascii_strncasecmp(comment, field, flen) == 0 &&
            comment[flen] == '=') {
            return g_strndup(comment + flen + 1, clen - flen - 1);
        }
        pos += clen;
    }
    return NULL;
}

/* Числовое поле: значение разбирается до первого нецифрового символа. */
static guint vorbis_uint_field(const guchar *data, gsize len, const char *field) {
    char *value = vorbis_field_value(data, len, field);
    if (!value) return 0;
    guint n = parse_uint_prefix(value);
    g_free(value);
    return n;
}

/* Читает блок VORBIS_COMMENT FLAC-файла (только метаданные в начале файла, без
 * загрузки аудиоданных). Возвращает данные блока (g_free) и их длину, либо NULL.
 * GStreamer отбрасывает TRACKNUMBER/DISCNUMBER, если значение не является чистым
 * числом (например Bandcamp пишет "2/"), поэтому номера и DISCSUBTITLE читаем
 * напрямую отсюда. */
static guchar *read_flac_vorbis_comment(const char *filepath, gsize *out_len) {
    *out_len = 0;

    gchar *lower = g_ascii_strdown(filepath, -1);
    gboolean is_flac = g_str_has_suffix(lower, ".flac");
    g_free(lower);
    if (!is_flac) return NULL;

    GFile *file = g_file_new_for_path(filepath);
    GFileInputStream *in = g_file_read(file, NULL, NULL);
    g_object_unref(file);
    if (!in) return NULL;

    guchar *result = NULL;
    guchar magic[4];
    gsize got = 0;
    if (g_input_stream_read_all(G_INPUT_STREAM(in), magic, 4, &got, NULL, NULL) &&
        got == 4 && memcmp(magic, "fLaC", 4) == 0) {
        for (;;) {
            guchar header[4];
            got = 0;
            if (!g_input_stream_read_all(G_INPUT_STREAM(in), header, 4, &got, NULL, NULL) || got != 4)
                break;

            guint type = header[0] & 0x7f;
            gsize block_len = ((guint)header[1] << 16) | ((guint)header[2] << 8) | (guint)header[3];

            if (type == 4) { /* VORBIS_COMMENT */
                guchar *buf = g_malloc(block_len);
                got = 0;
                if (g_input_stream_read_all(G_INPUT_STREAM(in), buf, block_len, &got, NULL, NULL) &&
                    got == block_len) {
                    result = buf;
                    *out_len = block_len;
                } else {
                    g_free(buf);
                }
                break;
            }

            if (header[0] & 0x80) break; /* последний блок метаданных */
            if (g_input_stream_skip(G_INPUT_STREAM(in), block_len, NULL, NULL) != (gssize)block_len)
                break;
        }
    }

    g_object_unref(in);
    return result;
}

/* Тело Vorbis-комментария из Ogg-контейнера (.ogg/.oga/.opus). Пакет с
 * комментарием — второй в потоке (после идентификационного заголовка): у Vorbis
 * он начинается с "\x03vorbis", у Opus — с "OpusTags". Дальше лежит та же
 * структура vendor + список полей, что и в FLAC-блоке VORBIS_COMMENT, поэтому
 * vorbis_field_value разбирает её без изменений. Читаем только начало файла и
 * прекращаем, как только собрали нужный пакет. */
static guchar *read_ogg_vorbis_comment(const char *filepath, gsize *out_len) {
    *out_len = 0;

    gchar *lower = g_ascii_strdown(filepath, -1);
    gboolean is_ogg = g_str_has_suffix(lower, ".ogg") ||
                      g_str_has_suffix(lower, ".oga") ||
                      g_str_has_suffix(lower, ".opus");
    g_free(lower);
    if (!is_ogg) return NULL;

    GFile *file = g_file_new_for_path(filepath);
    GFileInputStream *in = g_file_read(file, NULL, NULL);
    g_object_unref(file);
    if (!in) return NULL;

    /* Пакет может занимать несколько сегментов и страниц: накапливаем байты,
     * пока не встретим сегмент короче 255 — это признак конца пакета. */
    GByteArray *packet = g_byte_array_new();
    guchar *result = NULL;
    gint completed = 0; /* сколько пакетов уже завершено */
    gboolean stop = FALSE;
    /* Комментарий лежит в самом начале, но битый файл не должен заставить нас
     * накапливать пакет неограниченно. */
    const gsize max_packet = 4 * 1024 * 1024;

    while (!stop) {
        guchar header[27];
        gsize got = 0;
        if (!g_input_stream_read_all(G_INPUT_STREAM(in), header, sizeof header, &got, NULL, NULL) ||
            got != sizeof header || memcmp(header, "OggS", 4) != 0 || header[4] != 0)
            break; /* не Ogg или конец файла */

        guint nsegs = header[26];
        guchar seg_table[255];
        if (nsegs > 0) {
            got = 0;
            if (!g_input_stream_read_all(G_INPUT_STREAM(in), seg_table, nsegs, &got, NULL, NULL) ||
                got != nsegs)
                break;
        }

        for (guint s = 0; s < nsegs && !stop; s++) {
            guint seg_len = seg_table[s];
            if (seg_len > 0) {
                guchar buf[255];
                got = 0;
                if (!g_input_stream_read_all(G_INPUT_STREAM(in), buf, seg_len, &got, NULL, NULL) ||
                    got != seg_len) {
                    stop = TRUE;
                    break;
                }
                g_byte_array_append(packet, buf, seg_len);
            }

            if (seg_len < 255) { /* конец пакета */
                if (completed == 1) {
                    /* Второй пакет — заголовок комментария. */
                    gsize off = 0;
                    if (packet->len >= 7 && memcmp(packet->data, "\x03vorbis", 7) == 0)
                        off = 7;
                    else if (packet->len >= 8 && memcmp(packet->data, "OpusTags", 8) == 0)
                        off = 8;
                    if (off > 0 && packet->len > off) {
                        gsize blen = packet->len - off;
                        result = g_malloc(blen);
                        memcpy(result, packet->data + off, blen);
                        *out_len = blen;
                    }
                    stop = TRUE;
                    break;
                }
                completed++;
                g_byte_array_set_size(packet, 0);
            }

            if (packet->len > max_packet) {
                stop = TRUE;
                break;
            }
        }
    }

    g_byte_array_unref(packet);
    g_object_unref(in);
    return result;
}

/* Блок Vorbis-комментария нужного формата: FLAC-блок или Ogg/Opus-пакет.
 * Возвращает данные (g_free) и длину либо NULL. */
static guchar *read_vorbis_comment(const char *filepath, gsize *out_len) {
    guchar *vorbis = read_flac_vorbis_comment(filepath, out_len);
    if (vorbis) return vorbis;
    return read_ogg_vorbis_comment(filepath, out_len);
}

/* Собирает ISO-дату «ГГГГ», «ГГГГ-ММ» или «ГГГГ-ММ-ДД» из доступных полей. */
static char *build_iso_date(guint y, guint m, guint d) {
    if (y == 0) return NULL;
    if (m >= 1 && m <= 12) {
        if (d >= 1 && d <= 31)
            return g_strdup_printf("%04u-%02u-%02u", y, m, d);
        return g_strdup_printf("%04u-%02u", y, m);
    }
    return g_strdup_printf("%04u", y);
}

/* Дата релиза: тег может содержать только год, год и месяц или полную дату —
 * поэтому возвращаем ISO-строку целиком (владеет вызывающий), а не отдельный
 * год. NULL, если дата отсутствует. */
static char *extract_date(const GstTagList *tags) {
    if (!tags) return NULL;

    GstDateTime *dt = NULL;
    if (gst_tag_list_get_date_time(tags, GST_TAG_DATE_TIME, &dt) && dt) {
        guint y = gst_date_time_has_year(dt) ? (guint)gst_date_time_get_year(dt) : 0;
        guint m = gst_date_time_has_month(dt) ? (guint)gst_date_time_get_month(dt) : 0;
        guint d = gst_date_time_has_day(dt) ? (guint)gst_date_time_get_day(dt) : 0;
        gst_date_time_unref(dt);
        char *iso = build_iso_date(y, m, d);
        if (iso) return iso;
    }

    GDate *date = NULL;
    if (gst_tag_list_get_date(tags, GST_TAG_DATE, &date) && date) {
        gboolean valid = g_date_valid(date);
        guint y = valid ? (guint)g_date_get_year(date) : 0;
        guint m = valid ? (guint)g_date_get_month(date) : 0;
        guint d = valid ? (guint)g_date_get_day(date) : 0;
        g_date_free(date);
        return build_iso_date(y, m, d);
    }

    return NULL;
}

/* Собирает все значения тега в одну строку через «; »: GStreamer хранит
 * повторяющиеся поля (несколько ARTIST/GENRE в FLAC/Ogg и ID3v2.4) как список,
 * а модель и группировка ожидают одну строку, которую затем делят
 * track_split_artists/track_split_genres (разделитель «;» им знаком). NULL, если
 * тега нет или все значения пусты. */
static char *tag_join_values(const GstTagList *tags, const char *tag) {
    if (!tags) return NULL;

    GString *out = NULL;
    for (guint i = 0; ; i++) {
        char *val = NULL;
        if (!gst_tag_list_get_string_index(tags, tag, i, &val) || !val) break;
        if (*val) {
            if (out) g_string_append(out, "; ");
            else out = g_string_new(NULL);
            g_string_append(out, val);
        }
        g_free(val);
    }
    return out ? g_string_free(out, FALSE) : NULL;
}

/* Разбирает один файл и возвращает трек (или NULL). Вызывается из нескольких
 * потоков, поэтому каждый поток использует собственный GstDiscoverer. */
Track *scanner_discover_file(GstDiscoverer *discoverer, const char *filepath) {
    char *uri = gst_filename_to_uri(filepath, NULL);
    if (!uri) return NULL;

    GError *err = NULL;
    GstDiscovererInfo *info = gst_discoverer_discover_uri(discoverer, uri, &err);
    if (err) {
        g_error_free(err);
        g_free(uri);
        return NULL;
    }

    Track *result = NULL;
    if (gst_discoverer_info_get_result(info) == GST_DISCOVERER_OK) {
        const GstTagList *tags = gst_discoverer_info_get_tags(info);
        char *title = NULL, *artist = NULL, *album = NULL, *album_artist = NULL, *genre = NULL;
        char *label = NULL;
        guint track_number = 0;
        guint disc_number = 0;

        if (!tags || !gst_tag_list_get_string(tags, GST_TAG_TITLE, &title))
            title = g_path_get_basename(filepath);

        /* ARTIST/ALBUM_ARTIST/GENRE могут быть заданы несколько раз — берём все
         * значения, а не только первое (иначе теряются соавторы и жанры). */
        if (!(artist = tag_join_values(tags, GST_TAG_ARTIST)))
            artist = g_strdup(_("Неизвестный исполнитель"));

        if (!tags || !gst_tag_list_get_string(tags, GST_TAG_ALBUM, &album))
            album = g_strdup(TRACK_UNKNOWN_ALBUM);

        if (!(album_artist = tag_join_values(tags, GST_TAG_ALBUM_ARTIST)))
            album_artist = g_strdup(artist);

        if (!(genre = tag_join_values(tags, GST_TAG_GENRE)))
            genre = g_strdup(_("Без жанра"));

        /* Лейбл (издатель): GStreamer отдаёт его тегом организации (ID3 TPUB,
         * Vorbis ORGANIZATION). Пустой тег оставляем NULL — на странице альбома
         * строка лейбла тогда не показывается. */
        if (tags) gst_tag_list_get_string(tags, GST_TAG_ORGANIZATION, &label);

        if (tags) {
            gst_tag_list_get_uint(tags, GST_TAG_TRACK_NUMBER, &track_number);
            gst_tag_list_get_uint(tags, GST_TAG_ALBUM_VOLUME_NUMBER, &disc_number);
        }

        char *date = extract_date(tags);
        /* Встроенная картинка в приоритете; если её нет — файл обложки рядом. */
        char *cover_path = extract_and_cache_cover_locked(tags);
        if (!cover_path) cover_path = find_external_cover(filepath);

        /* Длительность из discoverer приходит в наносекундах; в модели храним
         * секунды — этого достаточно для показа и сортировки. */
        guint duration = 0;
        GstClockTime dur_ns = gst_discoverer_info_get_duration(info);
        if (dur_ns != GST_CLOCK_TIME_NONE) duration = (guint)(dur_ns / GST_SECOND);

        result = track_new(uri, title, artist, album, album_artist,
                           genre, label, track_number, disc_number, NULL,
                           date, cover_path, duration);

        /* Паспорт файла — для инкрементального сравнения при следующем скане. */
        gint64 mtime = 0;
        guint64 size = 0;
        if (stat_file(filepath, &mtime, &size)) {
            result->mtime = mtime;
            result->size  = size;
        }

        g_free(title);
        g_free(artist);
        g_free(album);
        g_free(album_artist);
        g_free(genre);
        g_free(label);
        g_free(date);
        g_free(cover_path);
    }

    gst_discoverer_info_unref(info);
    g_free(uri);
    return result;
}

/* Дозаполняет метаданные, которые GStreamer не отдаёт или отдаёт не полностью,
 * из блока Vorbis-комментария (FLAC, Ogg, Opus): номера/подпись диска (GStreamer
 * отбрасывает TRACKNUMBER/DISCNUMBER вида «2/») и лейбл (распространённый тег
 * LABEL, который GStreamer не мапит в организацию; ORGANIZATION он читает сам).
 * Читается только для файлов, где это действительно нужно, чтобы не открывать
 * каждый файл лишний раз. */
static void refine_extended_metadata(Track *t, const char *filepath) {
    gsize vlen = 0;
    guchar *vorbis = read_vorbis_comment(filepath, &vlen);
    if (!vorbis) return;

    if (t->track_number == 0) {
        guint n = vorbis_uint_field(vorbis, vlen, "TRACKNUMBER");
        if (n > 0) t->track_number = n;
    }
    if (t->disc_number == 0) {
        guint n = vorbis_uint_field(vorbis, vlen, "DISCNUMBER");
        if (n > 0) t->disc_number = n;
    }
    if (!t->disc_subtitle) {
        char *sub = vorbis_field_value(vorbis, vlen, "DISCSUBTITLE");
        if (!sub) sub = vorbis_field_value(vorbis, vlen, "DISCTITLE");
        t->disc_subtitle = sub;
    }
    if (!t->label) {
        char *lab = vorbis_field_value(vorbis, vlen, "LABEL");
        if (!lab) lab = vorbis_field_value(vorbis, vlen, "PUBLISHER");
        t->label = lab;
    }
    g_free(vorbis);
}

/* ===== параллельное сканирование =====
 * Метаданные каждого файла извлекаются синхронным API GStreamer, но несколько
 * файлов обрабатываются одновременно: на больших медиатеках (десятки тысяч
 * файлов) это в разы быстрее последовательного обхода. Порядок результатов
 * сохраняется — файлы сначала собираются списком, а треки раскладываются по
 * своим индексам. */

/* Собирает пути аудиофайлов рекурсивным обходом (быстро, без GStreamer).
 * seen — множество уже собранных путей: папки могут вкладываться друг в друга,
 * и один файл не должен попасть в список дважды. */
static void collect_audio_files(const char *dir_path, GPtrArray *files, GHashTable *seen) {
    GDir *dir = g_dir_open(dir_path, 0, NULL);
    if (!dir) return;

    const char *name;
    while ((name = g_dir_read_name(dir)) != NULL) {
        if (name[0] == '.') continue;
        char *full_path = g_build_filename(dir_path, name, NULL);

        /* Символические ссылки пропускаем: ссылка на каталог-предок зациклила бы
         * обход (seen дедуплицирует только по строке пути, см. playlist.c). */
        if (g_file_test(full_path, G_FILE_TEST_IS_SYMLINK)) {
            g_free(full_path);
        } else if (g_file_test(full_path, G_FILE_TEST_IS_DIR)) {
            collect_audio_files(full_path, files, seen);
            g_free(full_path);
        } else if (scanner_is_audio_file(name)) {
            if (g_hash_table_add(seen, g_strdup(full_path)))
                g_ptr_array_add(files, full_path); /* владение переходит массиву */
            else
                g_free(full_path);
        } else {
            g_free(full_path);
        }
    }
    g_dir_close(dir);
}

#define SCAN_MAX_THREADS 8

typedef struct {
    GPtrArray *files;          /* char* (заимствованы) */
    Track **results;           /* трек по индексу файла */
    const gboolean *discover;  /* TRUE — файл новый/изменённый, нужно чтение тегов */
    gint next;                 /* atomic-счётчик следующего файла */
} ScanWork;

static gpointer scan_worker_thread(gpointer data) {
    ScanWork *work = data;
    GstDiscoverer *discoverer = gst_discoverer_new(SCANNER_DISCOVER_TIMEOUT, NULL);
    if (!discoverer) return NULL;

    for (;;) {
        gint index = g_atomic_int_add(&work->next, 1);
        if (index >= (gint)work->files->len) break;
        if (!work->discover[index]) continue; /* трек уже взят из кэша */
        work->results[index] = scanner_discover_file(discoverer,
                                                     g_ptr_array_index(work->files, index));
    }

    if (discoverer) gst_object_unref(discoverer);
    return NULL;
}

/* Второй проход (Vorbis-комментарий) — тоже файловый ввод-вывод, поэтому
 * раскладывается по потокам так же, как основной разбор. Флаги «нужно ли
 * дочитывать» считаются заранее (в главном потоке), рабочим остаётся только
 * независимый разбор своих файлов. */
typedef struct {
    GPtrArray *files;          /* char* (заимствованы) */
    Track **results;           /* трек по индексу файла */
    const gboolean *need_refine;
    gint next;                 /* atomic-счётчик следующего файла */
} RefineWork;

static gpointer refine_worker_thread(gpointer data) {
    RefineWork *work = data;
    for (;;) {
        gint index = g_atomic_int_add(&work->next, 1);
        if (index >= (gint)work->files->len) break;
        if (!work->need_refine[index]) continue;
        refine_extended_metadata(work->results[index],
                                 g_ptr_array_index(work->files, index));
    }
    return NULL;
}

static void scan_thread_func(GTask *task, gpointer source_object, gpointer task_data, GCancellable *cancellable) {
    (void)source_object;
    (void)task_data;
    (void)cancellable;

    GPtrArray *files = g_ptr_array_new_with_free_func(g_free);
    /* Обходим все настроенные папки медиатеки. Список берём снимком: пользователь
     * может менять его в настройках во время сканирования. */
    char **folders = settings_music_folders_snapshot();
    GHashTable *seen_paths = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    for (guint i = 0; folders[i] != NULL; i++)
        collect_audio_files(folders[i], files, seen_paths);
    g_hash_table_destroy(seen_paths);
    g_strfreev(folders);

    /* Снимок URI, которые были в кэше до скана. Чистим только реально
     * исчезнувшие записи: файл, добавленный watcher'ом во время скана, в снимок
     * не попал и не будет удалён устаревшим present-набором сканера. */
    GHashTable *known = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    {
        GPtrArray *before = cache_snapshot_tracks();
        for (guint i = 0; i < before->len; i++)
            g_hash_table_add(known, g_strdup(((Track *)g_ptr_array_index(before, i))->uri));
        g_ptr_array_unref(before);
    }

    Track **results = g_new0(Track *, files->len);
    gboolean *discover = g_new0(gboolean, files->len);
    /* URI всех файлов на диске: по нему чистим кэш от исчезнувших записей. */
    GHashTable *present = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);

    /* Быстрая сверка (mtime, size): неизменённые файлы берём из кэша и не
     * открываем GStreamer'ом — на большой медиатеке это основной выигрыш. */
    for (guint i = 0; i < files->len; i++) {
        const char *path = g_ptr_array_index(files, i);
        char *uri = g_filename_to_uri(path, NULL, NULL);
        if (!uri) {
            discover[i] = TRUE;
            continue;
        }
        g_hash_table_add(present, uri); /* владение переходит таблице */

        gint64 mtime = 0;
        guint64 size = 0;
        stat_file(path, &mtime, &size);

        Track *cached = cache_lookup_track(uri);
        /* Файл не изменился, но извлечённая обложка могла исчезнуть (уборщик
         * кэша, ручное удаление). Паспорт (mtime+size) при этом совпадает, и без
         * этой проверки обложку никогда не извлечь заново — карточка навсегда
         * остаётся без картинки. */
        gboolean cover_missing = cached && cached->cover_path && *cached->cover_path &&
                                 !g_file_test(cached->cover_path, G_FILE_TEST_EXISTS);
        if (cached && cached->mtime == mtime && cached->size == size && !cover_missing) {
            results[i] = cached; /* теги не изменились — читать заново не нужно */
        } else {
            track_unref(cached);
            discover[i] = TRUE;
        }
    }

    ScanWork work = { files, results, discover, 0 };

    guint n_threads = g_get_num_processors();
    if (n_threads < 2) n_threads = 2;
    if (n_threads > SCAN_MAX_THREADS) n_threads = SCAN_MAX_THREADS;
    if (files->len < n_threads) n_threads = MAX(files->len, 1u);

    GThread *threads[SCAN_MAX_THREADS] = { NULL };
    for (guint i = 0; i < n_threads; i++) {
        threads[i] = g_thread_new("tunes-scan", scan_worker_thread, &work);
    }
    for (guint i = 0; i < n_threads; i++) {
        g_thread_join(threads[i]);
    }

    /* Второй проход: дочитываем блоки Vorbis-комментария только там, где это
     * нужно. Сначала определяем многодисковые альбомы (max номер диска > 1),
     * затем для их треков и для треков без номера (Bandcamp «2/») вытаскиваем
     * DISCNUMBER/DISCSUBTITLE; отдельно — для треков без лейбла, чтобы поймать
     * распространённый тег LABEL. Так на файлах без проблемных тегов лишнего
     * открытия не происходит. */
    GHashTable *album_max_disc = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    for (guint i = 0; i < files->len; i++) {
        Track *t = results[i];
        if (!t) continue;
        char *key = g_strdup_printf("%s\x1f%s",
                                    t->album_artist ? t->album_artist : "",
                                    t->album ? t->album : "");
        guint cur = GPOINTER_TO_UINT(g_hash_table_lookup(album_max_disc, key));
        if (t->disc_number > cur) {
            g_hash_table_replace(album_max_disc, key, GUINT_TO_POINTER(MAX(t->disc_number, 1u)));
        } else {
            g_free(key);
        }
    }
    /* Флаги «нужно дочитывать» считаем заранее: в потоках остаётся только
     * независимый разбор файлов, без разделяемых структур. */
    gboolean *need_refine = g_new0(gboolean, files->len);
    for (guint i = 0; i < files->len; i++) {
        Track *t = results[i];
        if (!t || !discover[i]) continue; /* у взятых из кэша данные уже полны */
        char *key = g_strdup_printf("%s\x1f%s",
                                    t->album_artist ? t->album_artist : "",
                                    t->album ? t->album : "");
        guint max_disc = GPOINTER_TO_UINT(g_hash_table_lookup(album_max_disc, key));
        g_free(key);
        if (t->track_number == 0 || max_disc > 1 || !t->label)
            need_refine[i] = TRUE;
    }
    g_hash_table_destroy(album_max_disc);

    RefineWork refine_work = { files, results, need_refine, 0 };
    GThread *refine_threads[SCAN_MAX_THREADS] = { NULL };
    for (guint i = 0; i < n_threads; i++)
        refine_threads[i] = g_thread_new("tunes-refine", refine_worker_thread, &refine_work);
    for (guint i = 0; i < n_threads; i++)
        g_thread_join(refine_threads[i]);
    g_free(need_refine);

    GPtrArray *tracks = g_ptr_array_new_with_free_func((GDestroyNotify)track_unref);
    gint64 now = g_get_real_time() / G_USEC_PER_SEC;
    for (guint i = 0; i < files->len; i++) {
        if (results[i]) {
            /* Дата добавления в медиатеку: у уже известного файла сохраняем
             * прежнее значение (пересканирование и правки тегов её не сбивают),
             * у нового — фиксируем текущий момент. Взятый из кэша трек уже
             * канонический и хранит added сам, лишний поиск ему не нужен. */
            if (discover[i]) {
                Track *prev = cache_lookup_track(results[i]->uri);
                if (prev) {
                    if (prev->added != 0) results[i]->added = prev->added;
                    track_unref(prev);
                }
            }
            if (results[i]->added == 0) results[i]->added = now;

            cache_put_track(results[i]);
            g_ptr_array_add(tracks, results[i]);
        }
    }
    cache_prune_missing(present, known);

    g_hash_table_destroy(present);
    g_hash_table_destroy(known);
    g_free(discover);
    g_free(results);
    g_ptr_array_unref(files);

    cache_schedule_flush();

    /* Убираем обложки, на которые больше не ссылается ни один трек. */
    prune_unused_covers();

    g_task_return_pointer(task, tracks, (GDestroyNotify)g_ptr_array_unref);
}

void scanner_scan_async(GCancellable *cancellable, GAsyncReadyCallback callback, gpointer user_data) {
    GTask *task = g_task_new(NULL, cancellable, callback, user_data);
    g_task_run_in_thread(task, scan_thread_func);
    g_object_unref(task);
}

GPtrArray *scanner_scan_finish(GAsyncResult *res, GError **error) {
    return g_task_propagate_pointer(G_TASK(res), error);
}

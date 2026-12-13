#include "view_library.h"
#include "tab_albums.h"
#include "tab_artists.h"
#include "tab_genres.h"
#include "tab_releases.h"
#include "tab_tracks.h"
#include "track.h"
#include <glib/gi18n.h>

struct _ViewLibrary {
    Player *player;
    TabReleases *recently_added; /* «Недавно добавленные» — релизы по дате добавления */
    TabReleases *new_releases;   /* «Новые релизы» — релизы по дате выхода */
    TabAlbums *albums;
    TabArtists *artists;
    TabArtists *album_artists; /* «Артисты альбомов» — только тег album_artist */
    TabAlbums *liked_albums;   /* «Любимые альбомы» */
    TabArtists *liked_artists; /* «Любимые артисты» */
    TabGenres *genres;
    TabTracks *tracks;
    TabTracks *singles; /* «Синглы» — треки без альбома */

    /* Текущая медиатека и признак того, что раздел уже наполнен ею. Наполняем
     * раздел только когда его открывают: построение карточек скрытых вкладок
     * создаёт тысячи виджетов, из-за чего GTK при ресайзе окна пересчитывает
     * стили всего дерева и окно подвисает. */
    GPtrArray *all_tracks;
    char *active_section;
    gboolean pop_recently_added, pop_new_releases, pop_albums, pop_artists,
             pop_album_artists, pop_liked_albums, pop_liked_artists, pop_genres,
             pop_tracks, pop_singles;
};

/* Наполняет один раздел текущей медиатекой, если он ещё не наполнен. */
static void view_library_populate_section(ViewLibrary *lv, const char *page_id) {
    if (!page_id) return;

    if (g_strcmp0(page_id, "recently-added") == 0) {
        if (!lv->pop_recently_added) { lv->pop_recently_added = TRUE; tab_releases_set_tracks(lv->recently_added, lv->all_tracks); }
    } else if (g_strcmp0(page_id, "new-releases") == 0) {
        if (!lv->pop_new_releases) { lv->pop_new_releases = TRUE; tab_releases_set_tracks(lv->new_releases, lv->all_tracks); }
    } else if (g_strcmp0(page_id, "albums") == 0) {
        if (!lv->pop_albums) { lv->pop_albums = TRUE; tab_albums_set_tracks(lv->albums, lv->all_tracks); }
    } else if (g_strcmp0(page_id, "artists") == 0) {
        if (!lv->pop_artists) { lv->pop_artists = TRUE; tab_artists_set_tracks(lv->artists, lv->all_tracks); }
    } else if (g_strcmp0(page_id, "album-artists") == 0) {
        if (!lv->pop_album_artists) { lv->pop_album_artists = TRUE; tab_artists_set_tracks(lv->album_artists, lv->all_tracks); }
    } else if (g_strcmp0(page_id, "favorite-albums") == 0) {
        if (!lv->pop_liked_albums) { lv->pop_liked_albums = TRUE; tab_albums_set_tracks(lv->liked_albums, lv->all_tracks); }
    } else if (g_strcmp0(page_id, "favorite-artists") == 0) {
        if (!lv->pop_liked_artists) { lv->pop_liked_artists = TRUE; tab_artists_set_tracks(lv->liked_artists, lv->all_tracks); }
    } else if (g_strcmp0(page_id, "genres") == 0) {
        if (!lv->pop_genres) { lv->pop_genres = TRUE; tab_genres_set_tracks(lv->genres, lv->all_tracks); }
    } else if (g_strcmp0(page_id, "tracks") == 0) {
        if (!lv->pop_tracks) { lv->pop_tracks = TRUE; tab_tracks_set_tracks(lv->tracks, lv->all_tracks); }
    } else if (g_strcmp0(page_id, "singles") == 0) {
        if (!lv->pop_singles) { lv->pop_singles = TRUE; tab_tracks_set_tracks(lv->singles, lv->all_tracks); }
    }
}

void view_library_activate_section(ViewLibrary *lv, const char *page_id) {
    if (!lv) return;
    g_free(lv->active_section);
    lv->active_section = g_strdup(page_id);
    view_library_populate_section(lv, page_id);
}

ViewLibrary *view_library_new(Player *player, AdwOverlaySplitView *split_view) {
    ViewLibrary *lv = g_new0(ViewLibrary, 1);
    lv->player  = player;
    lv->recently_added = tab_releases_new(player, split_view, _("Недавно добавленные"),
                                           DISCOGRAPHY_SORT_ADDED);
    lv->new_releases = tab_releases_new(player, split_view, _("Новые релизы"),
                                         DISCOGRAPHY_SORT_RELEASE);
    lv->albums  = tab_albums_new(player, split_view, FALSE);
    lv->artists = tab_artists_new(player, split_view, TAB_ARTISTS_ALL);
    lv->album_artists = tab_artists_new(player, split_view, TAB_ARTISTS_ALBUM);
    lv->liked_albums  = tab_albums_new(player, split_view, TRUE);
    lv->liked_artists = tab_artists_new(player, split_view, TAB_ARTISTS_LIKED);
    lv->genres  = tab_genres_new(player, split_view);
    lv->tracks  = tab_tracks_new(player, split_view, FALSE);
    lv->singles = tab_tracks_new(player, split_view, TRUE);
    return lv;
}

void view_library_attach_to_stack(ViewLibrary *lv, GtkStack *stack) {
    gtk_stack_add_named(stack, tab_releases_get_widget(lv->recently_added), "recently-added");
    gtk_stack_add_named(stack, tab_releases_get_widget(lv->new_releases),   "new-releases");
    gtk_stack_add_named(stack, tab_albums_get_widget(lv->albums),   "albums");
    gtk_stack_add_named(stack, tab_artists_get_widget(lv->artists), "artists");
    gtk_stack_add_named(stack, tab_artists_get_widget(lv->album_artists), "album-artists");
    gtk_stack_add_named(stack, tab_albums_get_widget(lv->liked_albums),   "favorite-albums");
    gtk_stack_add_named(stack, tab_artists_get_widget(lv->liked_artists), "favorite-artists");
    gtk_stack_add_named(stack, tab_genres_get_widget(lv->genres),   "genres");
    gtk_stack_add_named(stack, tab_tracks_get_widget(lv->tracks),   "tracks");
    gtk_stack_add_named(stack, tab_tracks_get_widget(lv->singles),  "singles");
}

void view_library_set_tracks(ViewLibrary *lv, GPtrArray *tracks) {
    if (lv->all_tracks) g_ptr_array_unref(lv->all_tracks);
    lv->all_tracks = tracks ? g_ptr_array_ref(tracks) : NULL;

    /* Медиатека сменилась — разделы нужно наполнить заново, но только при
     * открытии. Активный раздел (обычно «Альбомы») наполняем сразу. */
    lv->pop_recently_added = lv->pop_new_releases = lv->pop_albums = FALSE;
    lv->pop_artists = lv->pop_album_artists = lv->pop_liked_albums = FALSE;
    lv->pop_liked_artists = lv->pop_genres = lv->pop_tracks = lv->pop_singles = FALSE;
    view_library_populate_section(lv, lv->active_section ? lv->active_section : "albums");
}

void view_library_regroup_artists(ViewLibrary *lv, GPtrArray *tracks) {
    if (lv->all_tracks) g_ptr_array_unref(lv->all_tracks);
    lv->all_tracks = tracks ? g_ptr_array_ref(tracks) : NULL;
    /* Перегруппировка затрагивает только уже наполненные разделы; остальные
     * получат новую медиатеку при открытии. */
    if (lv->pop_artists) tab_artists_set_tracks(lv->artists, lv->all_tracks);
    if (lv->pop_album_artists) tab_artists_set_tracks(lv->album_artists, lv->all_tracks);
    if (lv->pop_liked_artists) tab_artists_set_tracks(lv->liked_artists, lv->all_tracks);
    /* Раздел «Жанры» строит карточки исполнителей через track_split_artists,
     * поэтому смена разбиения исполнителей затрагивает и его. */
    if (lv->pop_genres) tab_genres_set_tracks(lv->genres, lv->all_tracks);
}

void view_library_regroup_genres(ViewLibrary *lv, GPtrArray *tracks) {
    if (lv->all_tracks) g_ptr_array_unref(lv->all_tracks);
    lv->all_tracks = tracks ? g_ptr_array_ref(tracks) : NULL;
    if (lv->pop_genres) tab_genres_set_tracks(lv->genres, lv->all_tracks);
}

void view_library_select_genre(ViewLibrary *lv, const char *genre) {
    tab_genres_select_genre(lv->genres, genre);
}

void view_library_refresh_playing(ViewLibrary *lv) {
    Track *cur = player_get_current_track(lv->player);
    const char *uri = cur ? cur->uri : NULL;

    tab_releases_refresh_playing(lv->recently_added, uri);
    tab_releases_refresh_playing(lv->new_releases, uri);
    tab_albums_refresh_playing(lv->albums, uri);
    tab_artists_refresh_playing(lv->artists, uri);
    tab_artists_refresh_playing(lv->album_artists, uri);
    tab_albums_refresh_playing(lv->liked_albums, uri);
    tab_artists_refresh_playing(lv->liked_artists, uri);
    tab_genres_refresh_playing(lv->genres, uri);
    tab_tracks_refresh_playing(lv->tracks, uri);
    tab_tracks_refresh_playing(lv->singles, uri);
}

void view_library_open_album(ViewLibrary *lv, const char *section,
                             const char *album, const char *album_artist) {
    /* Открываем альбом в том же разделе, где пользователь вызвал действие. */
    if (g_strcmp0(section, "recently-added") == 0) {
        tab_releases_open_album(lv->recently_added, album, album_artist);
    } else if (g_strcmp0(section, "new-releases") == 0) {
        tab_releases_open_album(lv->new_releases, album, album_artist);
    } else if (g_strcmp0(section, "artists") == 0) {
        tab_artists_open_album(lv->artists, album, album_artist);
    } else if (g_strcmp0(section, "album-artists") == 0) {
        tab_artists_open_album(lv->album_artists, album, album_artist);
    } else if (g_strcmp0(section, "favorite-artists") == 0) {
        tab_artists_open_album(lv->liked_artists, album, album_artist);
    } else if (g_strcmp0(section, "favorite-albums") == 0) {
        tab_albums_open_album(lv->liked_albums, album, album_artist);
    } else if (g_strcmp0(section, "genres") == 0) {
        tab_genres_open_album(lv->genres, album, album_artist);
    } else if (g_strcmp0(section, "tracks") == 0) {
        tab_tracks_open_album(lv->tracks, album, album_artist);
    } else if (g_strcmp0(section, "singles") == 0) {
        tab_tracks_open_album(lv->singles, album, album_artist);
    } else {
        tab_albums_open_album(lv->albums, album, album_artist);
    }
}

void view_library_open_artist(ViewLibrary *lv, const char *section, const char *artist) {
    /* Открываем страницу исполнителя в том же разделе, где пользователь вызвал
     * действие: вкладка не переключается, страница ложится в стек раздела. */
    if (g_strcmp0(section, "recently-added") == 0) {
        tab_releases_open_artist(lv->recently_added, artist);
    } else if (g_strcmp0(section, "new-releases") == 0) {
        tab_releases_open_artist(lv->new_releases, artist);
    } else if (g_strcmp0(section, "albums") == 0) {
        tab_albums_open_artist(lv->albums, artist);
    } else if (g_strcmp0(section, "album-artists") == 0) {
        tab_artists_open_artist(lv->album_artists, artist);
    } else if (g_strcmp0(section, "favorite-albums") == 0) {
        tab_albums_open_artist(lv->liked_albums, artist);
    } else if (g_strcmp0(section, "favorite-artists") == 0) {
        tab_artists_open_artist(lv->liked_artists, artist);
    } else if (g_strcmp0(section, "genres") == 0) {
        tab_genres_open_artist(lv->genres, artist);
    } else if (g_strcmp0(section, "tracks") == 0) {
        tab_tracks_open_artist(lv->tracks, artist);
    } else if (g_strcmp0(section, "singles") == 0) {
        tab_tracks_open_artist(lv->singles, artist);
    } else {
        tab_artists_open_artist(lv->artists, artist);
    }
}

MenuViewcontrols *view_library_get_menu_viewcontrols(ViewLibrary *lv) {
    return tab_albums_get_controls(lv->albums);
}

void view_library_free(ViewLibrary *lv) {
    if (!lv) return;
    tab_releases_free(lv->recently_added);
    tab_releases_free(lv->new_releases);
    tab_albums_free(lv->albums);
    tab_artists_free(lv->artists);
    tab_artists_free(lv->album_artists);
    tab_albums_free(lv->liked_albums);
    tab_artists_free(lv->liked_artists);
    tab_genres_free(lv->genres);
    tab_tracks_free(lv->tracks);
    tab_tracks_free(lv->singles);
    if (lv->all_tracks) g_ptr_array_unref(lv->all_tracks);
    g_free(lv->active_section);
    g_free(lv);
}

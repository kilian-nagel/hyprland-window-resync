#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wayland-client.h>
#include "protocols/ext-foreign-toplevel-list-v1-client-protocol.h"

/* One entry per window the compositor tells us about. */
struct window {
    struct wl_list link;
    struct ext_foreign_toplevel_handle_v1 *handle;
    char *identifier;   /* stable, unique ID for this window */
    char *app_id;
    char *title;
};

struct our_state {
    struct ext_foreign_toplevel_list_v1 *toplevel_list;
    struct wl_list windows;   /* list of struct window */
};

/* ---------- ext_foreign_toplevel_handle_v1 events (one window) ---------- */

static void replace_string(char **dst, const char *src)
{
    free(*dst);
    *dst = strdup(src);
}

static void handle_identifier(void *data,
        struct ext_foreign_toplevel_handle_v1 *handle, const char *identifier)
{
    struct window *win = data;
    replace_string(&win->identifier, identifier);
}

static void handle_title(void *data,
        struct ext_foreign_toplevel_handle_v1 *handle, const char *title)
{
    struct window *win = data;
    replace_string(&win->title, title);
}

static void handle_app_id(void *data,
        struct ext_foreign_toplevel_handle_v1 *handle, const char *app_id)
{
    struct window *win = data;
    replace_string(&win->app_id, app_id);
}

static void handle_done(void *data,
        struct ext_foreign_toplevel_handle_v1 *handle)
{
    /* All properties of this window have been sent. */
}

static void free_window(struct window *win)
{
    wl_list_remove(&win->link);
    ext_foreign_toplevel_handle_v1_destroy(win->handle);
    free(win->identifier);
    free(win->app_id);
    free(win->title);
    free(win);
}

static void handle_closed(void *data,
        struct ext_foreign_toplevel_handle_v1 *handle)
{
    free_window(data);
}

static const struct ext_foreign_toplevel_handle_v1_listener handle_listener = {
    .closed = handle_closed,
    .done = handle_done,
    .title = handle_title,
    .app_id = handle_app_id,
    .identifier = handle_identifier,
};

/* ---------- ext_foreign_toplevel_list_v1 events (the window list) ---------- */

static void list_handle_toplevel(void *data,
        struct ext_foreign_toplevel_list_v1 *list,
        struct ext_foreign_toplevel_handle_v1 *handle)
{
    struct our_state *state = data;
    struct window *win = calloc(1, sizeof(*win));
    if (!win) {
        fprintf(stderr, "Out of memory\n");
        return;
    }
    win->handle = handle;
    wl_list_insert(state->windows.prev, &win->link);   /* append */
    ext_foreign_toplevel_handle_v1_add_listener(handle, &handle_listener, win);
}

static void list_handle_finished(void *data,
        struct ext_foreign_toplevel_list_v1 *list)
{
    struct our_state *state = data;
    ext_foreign_toplevel_list_v1_destroy(list);
    state->toplevel_list = NULL;
}

static const struct ext_foreign_toplevel_list_v1_listener list_listener = {
    .toplevel = list_handle_toplevel,
    .finished = list_handle_finished,
};

/* ---------- wl_registry events (globals) ---------- */

static void
registry_handle_global(void *data, struct wl_registry *registry,
        uint32_t name, const char *interface, uint32_t version)
{
    struct our_state *state = data;
    if (strcmp(interface, ext_foreign_toplevel_list_v1_interface.name) == 0) {
        state->toplevel_list = wl_registry_bind(
            registry, name, &ext_foreign_toplevel_list_v1_interface, 1);
        ext_foreign_toplevel_list_v1_add_listener(
            state->toplevel_list, &list_listener, state);
    }
}

static void
registry_handle_global_remove(void *data, struct wl_registry *registry,
        uint32_t name)
{
    // This space deliberately left blank
}

static const struct wl_registry_listener registry_listener = {
    .global = registry_handle_global,
    .global_remove = registry_handle_global_remove,
};

int main(int argc, char *argv[]) {
    struct wl_display *display = wl_display_connect(NULL);
    if (!display) {
        fprintf(stderr, "Failed to connect to Wayland display\n");
        return 1;
    }

    struct our_state state = { 0 };
    wl_list_init(&state.windows);

    struct wl_registry *registry = wl_display_get_registry(display);
    wl_registry_add_listener(registry, &registry_listener, &state);

    /* 1st roundtrip: receive the globals and bind the toplevel list. */
    wl_display_roundtrip(display);
    if (!state.toplevel_list) {
        fprintf(stderr, "Compositor does not support ext_foreign_toplevel_list_v1\n");
        wl_display_disconnect(display);
        return 1;
    }

    /* 2nd roundtrip: receive one `toplevel` event per window plus its
     * identifier/title/app_id/done events. */
    wl_display_roundtrip(display);

    int count = 0;
    struct window *win;
    wl_list_for_each(win, &state.windows, link) {
        printf("%-34s  %-25s  %s\n",
               win->identifier ? win->identifier : "?",
               win->app_id ? win->app_id : "",
               win->title ? win->title : "");
        count++;
    }
    printf("%d window(s)\n", count);

    /* Cleanup */
    struct window *tmp;
    wl_list_for_each_safe(win, tmp, &state.windows, link)
        free_window(win);
    if (state.toplevel_list) {
        ext_foreign_toplevel_list_v1_stop(state.toplevel_list);
        ext_foreign_toplevel_list_v1_destroy(state.toplevel_list);
    }
    wl_registry_destroy(registry);
    wl_display_disconnect(display);
    return 0;
}

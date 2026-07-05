/*
 * main.c - CLI parsing and PipeWire connection setup/teardown.
 *
 * See print_usage() in output.c for the full usage text, or run the
 * program with no arguments.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pipewire_glue.h"
#include "output.h"

int main(int argc, char *argv[])
{
    struct data data;
    memset(&data, 0, sizeof(data));
    data.format = OUTPUT_HUMAN;

    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }

    /* Collect positional args (device_id/"auto", "set", index)
     * separately from the --all/--json flags, so flags can appear
     * anywhere on the command line without disturbing positional
     * parsing. */
    const char *positional[3] = { NULL, NULL, NULL };
    int n_positional = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--all") == 0) {
            data.show_unavailable = true;
            continue;
        }
        if (strcmp(argv[i], "--json") == 0) {
            data.format = OUTPUT_JSON;
            continue;
        }
        if (n_positional < 3)
            positional[n_positional++] = argv[i];
    }

    if (n_positional < 1) {
        print_usage(argv[0]);
        return 1;
    }

    if (strcmp(positional[0], "auto") == 0) {
        data.auto_detect = true;
        data.phase = PHASE_DISCOVER;
    } else {
        data.auto_detect = false;
        data.phase = PHASE_ACT;
        data.target_device_id = (uint32_t) atoi(positional[0]);
    }

    if (n_positional >= 3 && strcmp(positional[1], "set") == 0) {
        data.mode = MODE_SET;
        data.set_index = atoi(positional[2]);
    } else {
        data.mode = MODE_LIST;
    }

    pw_init(&argc, &argv);

    data.loop = pw_main_loop_new(NULL);
    data.context = pw_context_new(pw_main_loop_get_loop(data.loop), NULL, 0);
    data.core = pw_context_connect(data.context, NULL, 0);
    if (data.core == NULL) {
        fprintf(stderr, "Connection to PipeWire failed.\n");
        return 1;
    }

    struct spa_hook core_listener;
    pw_core_add_listener(data.core, &core_listener, &core_events, &data);

    data.registry = pw_core_get_registry(data.core, PW_VERSION_REGISTRY, 0);
    pw_registry_add_listener(data.registry, &data.registry_listener,
                              &registry_events, &data);

    /* Safety net: give up after 3 seconds if nothing ever completes. */
    struct pw_loop *pwloop = pw_main_loop_get_loop(data.loop);
    struct spa_source *timeout_source =
        pw_loop_add_timer(pwloop, on_timeout, &data);
    struct timespec timeout_val = { .tv_sec = 3, .tv_nsec = 0 };
    pw_loop_update_timer(pwloop, timeout_source, &timeout_val, NULL, false);

    if (data.auto_detect) {
        /* Kick off discovery: request a sync right away. By the time
         * the server replies "done", it will have already sent us
         * every global that existed at connection time, including all
         * Audio/Device objects - registry_event_global() (in
         * pipewire_glue.c) collects them into data.discovered as they
         * arrive. */
        data.pending_seq = pw_core_sync(data.core, PW_ID_CORE, 0);
    }
    /* If not auto-detecting, registry_event_global() drives everything
     * itself once it sees the matching device id. */

    pw_main_loop_run(data.loop);

    pw_loop_destroy_source(pwloop, timeout_source);

    /*
     * Destruction order MUST be the reverse of creation: disconnect the
     * core first (this also cleans up the registry/proxies), then
     * destroy the context, and only at the very end the main loop.
     * Doing this in the wrong order (e.g. loop before context) causes a
     * crash, because the context tries to remove its event sources from
     * a loop that no longer exists.
     */
    pw_core_disconnect(data.core);
    pw_context_destroy(data.context);
    pw_main_loop_destroy(data.loop);
    pw_deinit();

    return 0;
}

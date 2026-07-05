#ifndef PW_PROFILE_TYPES_H
#define PW_PROFILE_TYPES_H

/*
 * Shared data types used across pipewire_glue.c, output.c and main.c.
 * This header intentionally contains ONLY types/constants, no function
 * declarations - those live in pipewire_glue.h and output.h, next to
 * the .c files that implement them.
 */

#include <stdint.h>
#include <stdbool.h>

#include <pipewire/pipewire.h>

#define MAX_PROFILES 64
#define MAX_DISCOVERED 32

struct profile_info {
    int32_t index;
    char description[256];
    int available;
};

struct discovered_device {
    uint32_t id;
    char description[256];
};

enum pw_profile_mode {
    MODE_LIST = 0,
    MODE_SET = 1,
};

/* Discovery phase collects every Audio/Device on the system without
 * binding anything, so we can decide whether to auto-select one or ask
 * the user to disambiguate. Act phase does the real work (bind, enum
 * profiles or set one) against a single, now-known device id. */
enum pw_profile_phase {
    PHASE_DISCOVER = 0,
    PHASE_ACT = 1,
};

enum pw_profile_output_format {
    OUTPUT_HUMAN = 0,
    OUTPUT_JSON = 1,
};

struct data {
    struct pw_main_loop *loop;
    struct pw_context *context;
    struct pw_core *core;
    struct pw_registry *registry;
    struct spa_hook registry_listener;

    struct pw_device *device;
    struct spa_hook device_listener;

    struct profile_info profiles[MAX_PROFILES];
    int n_profiles;

    struct discovered_device discovered[MAX_DISCOVERED];
    int n_discovered;

    bool auto_detect;
    enum pw_profile_phase phase;

    uint32_t target_device_id;
    enum pw_profile_mode mode;
    int32_t set_index;

    /* If false (default), profiles marked unavailable are hidden from
     * the listing output. Controlled by the --all CLI flag. */
    bool show_unavailable;

    /* Controlled by the --json CLI flag. */
    enum pw_profile_output_format format;

    int pending_seq;
    int found_device;

    /* Set whenever we intentionally quit the loop (success or a clean
     * error path), so the timeout callback knows not to fire. */
    bool finished;
};

#endif /* PW_PROFILE_TYPES_H */

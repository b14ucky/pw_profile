#ifndef PIPEWIRE_GLUE_H
#define PIPEWIRE_GLUE_H

/*
 * Declarations for pipewire_glue.c - everything that talks to
 * libpipewire directly (registry/device callbacks, binding, syncing,
 * sending param changes).
 */

#include "pw_profile_types.h"

void set_profile(struct data *data, int32_t index);
void bind_and_act(struct data *data, uint32_t id);
void on_timeout(void *userdata, uint64_t expirations);

extern const struct pw_device_events device_events;
extern const struct pw_registry_events registry_events;
extern const struct pw_core_events core_events;

#endif /* PIPEWIRE_GLUE_H */

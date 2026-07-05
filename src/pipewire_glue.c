/*
 * pipewire_glue.c - all the PipeWire-facing logic: registry/device
 * callbacks, binding, syncing, and sending param changes.
 */

#include <string.h>
#include <stdio.h>

#include <spa/param/props.h>
#include <spa/pod/builder.h>
#include <spa/pod/parser.h>
#include <spa/pod/iter.h>
#include <spa/utils/dict.h>

#include "pipewire_glue.h"
#include "output.h"

/* --- Receiving parameters (EnumProfile) from the device --- */
static void device_event_param(void *object, int seq, uint32_t id,
                                uint32_t index, uint32_t next,
                                const struct spa_pod *param)
{
    (void) seq;
    (void) index;
    (void) next;

    struct data *data = object;

    if (id != SPA_PARAM_EnumProfile || param == NULL)
        return;

    const struct spa_pod_object *obj = (const struct spa_pod_object *) param;
    const struct spa_pod_prop *prop;

    int32_t profile_index = -1;
    const char *description = NULL;
    int available = 1;

    SPA_POD_OBJECT_FOREACH(obj, prop) {
        switch (prop->key) {
        case SPA_PARAM_PROFILE_index:
            spa_pod_get_int(&prop->value, &profile_index);
            break;
        case SPA_PARAM_PROFILE_description:
            spa_pod_get_string(&prop->value, &description);
            break;
        case SPA_PARAM_PROFILE_available: {
            uint32_t avail_id = SPA_PARAM_AVAILABILITY_unknown;
            spa_pod_get_id(&prop->value, &avail_id);
            available = (avail_id != SPA_PARAM_AVAILABILITY_no);
            break;
        }
        default:
            break;
        }
    }

    if (profile_index >= 0 && description != NULL &&
        data->n_profiles < MAX_PROFILES) {
        struct profile_info *p = &data->profiles[data->n_profiles++];
        p->index = profile_index;
        strncpy(p->description, description, sizeof(p->description) - 1);
        p->description[sizeof(p->description) - 1] = '\0';
        p->available = available;
    }
}

const struct pw_device_events device_events = {
    PW_VERSION_DEVICE_EVENTS,
    .param = device_event_param,
};

/* --- Bind the chosen device and kick off the actual work (enum
 * profiles, or set one), then request a sync so we know when the
 * response(s) have arrived. --- */
void bind_and_act(struct data *data, uint32_t id)
{
    data->target_device_id = id;
    data->device = pw_registry_bind(data->registry, id,
                                     PW_TYPE_INTERFACE_Device,
                                     PW_VERSION_DEVICE, 0);
    pw_device_add_listener(data->device, &data->device_listener,
                            &device_events, data);

    data->found_device = 1;
    data->phase = PHASE_ACT;

    if (data->mode == MODE_LIST) {
        pw_device_enum_params((struct pw_device *) data->device, 0,
                               SPA_PARAM_EnumProfile, 0, UINT32_MAX, NULL);
    } else {
        set_profile(data, data->set_index);
    }

    /*
     * IMPORTANT: sync is sent ONLY NOW, after enum_params/set_profile,
     * not earlier. PipeWire processes requests in FIFO order on the
     * connection - if sync were sent earlier, "done" could come back
     * before the enum_params responses even arrived.
     */
    data->pending_seq = pw_core_sync(data->core, PW_ID_CORE, 0);
}

/* --- New global object appeared in the registry --- */
static void registry_event_global(void *object, uint32_t id,
                                   uint32_t permissions, const char *type,
                                   uint32_t version,
                                   const struct spa_dict *props)
{
    (void) permissions;
    (void) version;

    struct data *data = object;

    if (strcmp(type, PW_TYPE_INTERFACE_Device) != 0)
        return;

    const char *media_class =
        props ? spa_dict_lookup(props, "media.class") : NULL;
    if (!media_class || strcmp(media_class, "Audio/Device") != 0)
        return;

    const char *desc =
        props ? spa_dict_lookup(props, "device.description") : NULL;

    if (data->auto_detect) {
        /* During discovery we only record what we saw; binding and
         * acting happens later, once we know how many devices exist. */
        if (data->phase == PHASE_DISCOVER &&
            data->n_discovered < MAX_DISCOVERED) {
            struct discovered_device *d =
                &data->discovered[data->n_discovered++];
            d->id = id;
            strncpy(d->description, desc ? desc : "(no description)",
                    sizeof(d->description) - 1);
            d->description[sizeof(d->description) - 1] = '\0';
        }
        return;
    }

    /* Explicit device id was given on the command line. */
    if (data->target_device_id != 0 && id != data->target_device_id)
        return;

    if (data->format == OUTPUT_HUMAN)
        fprintf(stderr, "# found device id=%u (%s)\n", id, desc ? desc : "?");

    bind_and_act(data, id);
}

const struct pw_registry_events registry_events = {
    PW_VERSION_REGISTRY_EVENTS,
    .global = registry_event_global,
};

/* --- Core sync: signals that all responses have arrived --- */
static void on_core_done(void *object, uint32_t id, int seq)
{
    struct data *data = object;

    if (id != PW_ID_CORE || seq != data->pending_seq)
        return;

    if (data->phase == PHASE_DISCOVER) {
        if (data->n_discovered == 0) {
            print_no_device_found(data);
            data->finished = true;
            pw_main_loop_quit(data->loop);
        } else if (data->n_discovered == 1) {
            /* Exactly one candidate - just use it and keep the loop
             * running for the follow-up sync that bind_and_act()
             * triggers. */
            bind_and_act(data, data->discovered[0].id);
        } else {
            print_discovered_list(data);
            data->finished = true;
            pw_main_loop_quit(data->loop);
        }
        return;
    }

    /* PHASE_ACT */
    if (data->mode == MODE_LIST) {
        if (!data->found_device)
            print_no_device_found(data);
        else
            print_profiles(data);
    } else {
        print_set_result(data);
    }

    data->finished = true;
    pw_main_loop_quit(data->loop);
}

const struct pw_core_events core_events = {
    PW_VERSION_CORE_EVENTS,
    .done = on_core_done,
};

/* --- Safety net: if we haven't finished within X seconds, stop
 * waiting instead of hanging forever. --- */
void on_timeout(void *userdata, uint64_t expirations)
{
    (void) expirations;

    struct data *data = userdata;

    if (!data->finished) {
        print_timeout(data);
        pw_main_loop_quit(data->loop);
    }
}

/* --- Set the profile --- */
void set_profile(struct data *data, int32_t index)
{
    uint8_t buffer[1024];
    struct spa_pod_builder b = SPA_POD_BUILDER_INIT(buffer, sizeof(buffer));

    struct spa_pod *param = (struct spa_pod *) spa_pod_builder_add_object(&b,
        SPA_TYPE_OBJECT_ParamProfile, SPA_PARAM_Profile,
        SPA_PARAM_PROFILE_index, SPA_POD_Int(index),
        SPA_PARAM_PROFILE_save, SPA_POD_Bool(true));

    pw_device_set_param((struct pw_device *) data->device,
                         SPA_PARAM_Profile, 0, param);
}

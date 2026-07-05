/*
 * output.c - all human-readable and JSON formatting lives here.
 *
 * JSON mode is meant for machine consumers (e.g. Quickshell parsing
 * stdout), so JSON is always printed to stdout, even for "error" cases
 * like device-not-found or multiple-devices - the caller can check the
 * "error" key. Human mode keeps errors on stderr like before.
 */

#include <stdio.h>

#include "output.h"

static void json_print_escaped(const char *s)
{
    putchar('"');
    for (; *s; s++) {
        unsigned char c = (unsigned char) *s;
        switch (c) {
        case '"':  fputs("\\\"", stdout); break;
        case '\\': fputs("\\\\", stdout); break;
        case '\n': fputs("\\n", stdout); break;
        case '\t': fputs("\\t", stdout); break;
        default:
            if (c < 0x20)
                printf("\\u%04x", c);
            else
                putchar(c);
        }
    }
    putchar('"');
}

void print_usage(const char *prog)
{
    fprintf(stderr,
            "Usage:\n"
            "  %s auto [--all] [--json]             # auto-detect device, list profiles\n"
            "  %s auto set <index> [--json]         # auto-detect device, set profile\n"
            "  %s <device_id> [--all] [--json]      # list profiles for a device\n"
            "  %s <device_id> set <index> [--json]  # set profile for a device\n"
            "\n"
            "  --all   also show profiles marked unavailable (hidden by default)\n"
            "  --json  print machine-readable JSON on stdout instead of\n"
            "          human-readable text\n",
            prog, prog, prog, prog);
}

void print_profiles(const struct data *data)
{
    if (data->format == OUTPUT_JSON) {
        printf("{\"device_id\":%u,\"profiles\":[", data->target_device_id);

        int printed = 0;
        for (int i = 0; i < data->n_profiles; i++) {
            if (!data->profiles[i].available && !data->show_unavailable)
                continue;
            if (printed++)
                putchar(',');
            printf("{\"index\":%d,\"description\":",
                   data->profiles[i].index);
            json_print_escaped(data->profiles[i].description);
            printf(",\"available\":%s}",
                   data->profiles[i].available ? "true" : "false");
        }
        printf("]}\n");
        return;
    }

    printf("Profiles for device id=%u:\n", data->target_device_id);
    for (int i = 0; i < data->n_profiles; i++) {
        if (!data->profiles[i].available && !data->show_unavailable)
            continue;
        printf("  [%d] %s %s\n",
               data->profiles[i].index,
               data->profiles[i].description,
               data->profiles[i].available ? "" : "(unavailable)");
    }
}

void print_discovered_list(const struct data *data)
{
    if (data->format == OUTPUT_JSON) {
        printf("{\"error\":\"multiple_devices\",\"devices\":[");
        for (int i = 0; i < data->n_discovered; i++) {
            if (i)
                putchar(',');
            printf("{\"id\":%u,\"description\":", data->discovered[i].id);
            json_print_escaped(data->discovered[i].description);
            putchar('}');
        }
        printf("]}\n");
        return;
    }

    fprintf(stderr,
            "Multiple Audio/Device objects found, please specify one:\n");
    for (int i = 0; i < data->n_discovered; i++) {
        fprintf(stderr, "  %u  %s\n", data->discovered[i].id,
                data->discovered[i].description);
    }
}

void print_no_device_found(const struct data *data)
{
    if (data->format == OUTPUT_JSON) {
        printf("{\"error\":\"device_not_found\"}\n");
        return;
    }

    if (data->auto_detect)
        fprintf(stderr, "No Audio/Device objects found on the system.\n");
    else
        fprintf(stderr, "Audio/Device with id=%u not found\n",
                data->target_device_id);
}

void print_set_result(const struct data *data)
{
    if (data->format == OUTPUT_JSON) {
        printf("{\"device_id\":%u,\"set_index\":%d,\"status\":\"sent\"}\n",
               data->target_device_id, data->set_index);
        return;
    }

    printf("Request sent to set profile %d.\n", data->set_index);
}

void print_timeout(const struct data *data)
{
    if (data->format == OUTPUT_JSON) {
        printf("{\"error\":\"timeout\"}\n");
        return;
    }

    fprintf(stderr,
            "Timeout: PipeWire did not respond in time "
            "(check `wpctl status` / that pipewire is running)\n");
}

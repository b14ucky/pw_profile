#ifndef OUTPUT_H
#define OUTPUT_H

/*
 * Declarations for output.c - all human-readable and JSON formatting.
 */

#include "pw_profile_types.h"

void print_usage(const char *prog);
void print_profiles(const struct data *data);
void print_discovered_list(const struct data *data);
void print_no_device_found(const struct data *data);
void print_set_result(const struct data *data);
void print_timeout(const struct data *data);

#endif /* OUTPUT_H */

#include "temperature-device.h"

#include <dirent.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "safe_string.h"
#include "temperature-hal.h"

#define TEMP_HWMON_SYSFS_ROOT   "/sys/class/hwmon"
#define TEMP_THERMAL_SYSFS_ROOT "/sys/class/thermal"
#define TEMP_DEFAULT_CHANNEL    1U
#define TEMP_SCAN_PATH_SIZE     512U
#define TEMP_ATTR_PATH_SIZE     576U

typedef struct {
    temperature_configuration_t configuration;
    temperature_backend_t active_backend;
    char input_path[TEMP_ATTR_PATH_SIZE];
    char label[TEMPERATURE_NAME_LENGTH];
    bool configured;
} temperature_device_context_t;

static bool temperature_dir_exists(const char *path) {
    struct stat st;

    if ((path == NULL) || (stat(path, &st) != 0)) {
        return false;
    }
    return S_ISDIR(st.st_mode);
}

static bool temperature_file_exists(const char *path) {
    struct stat st;

    return (path != NULL) && (stat(path, &st) == 0);
}

static int32_t temperature_read_text(const char *path,
                                     char *buffer,
                                     size_t buffer_size) {
    FILE *file;

    if ((path == NULL) || (buffer == NULL) || (buffer_size == 0U)) {
        errno = EINVAL;
        return -1;
    }

    file = fopen(path, "r");
    if (file == NULL) {
        return -1;
    }

    if (fgets(buffer, (int)buffer_size, file) == NULL) {
        int saved_errno = errno;
        fclose(file);
        errno = saved_errno;
        return -1;
    }

    fclose(file);
    buffer[strcspn(buffer, "\r\n")] = '\0';
    return 0;
}

static int32_t temperature_read_i64(const char *path, int64_t *value) {
    char buffer[64] = {0};
    char *end = NULL;
    long long parsed;

    if (value == NULL) {
        errno = EINVAL;
        return -1;
    }

    if (temperature_read_text(path, buffer, sizeof(buffer)) != 0) {
        return -1;
    }

    errno = 0;
    parsed = strtoll(buffer, &end, 10);
    if ((errno != 0) || (end == buffer)) {
        errno = EINVAL;
        return -1;
    }

    *value = (int64_t)parsed;
    return 0;
}

static int32_t temperature_resolve_path(const char *input,
                                        const char *default_root,
                                        char *output,
                                        size_t output_size) {
    if ((input == NULL) || (input[0] == '\0')) {
        errno = EINVAL;
        return -1;
    }

    if (strchr(input, '/') != NULL) {
        if (safe_string_copy(output, input, output_size) >= output_size) {
            errno = ENAMETOOLONG;
            return -1;
        }
        return 0;
    }

    if (!safe_sprintf(output, output_size, "%s/%s", default_root, input)) {
        errno = ENAMETOOLONG;
        return -1;
    }

    return 0;
}

static int32_t temperature_find_by_attr(const char *root_dir,
                                        const char *entry_prefix,
                                        const char *attr_name,
                                        const char *expected_value,
                                        char *matched_dir,
                                        size_t matched_dir_size) {
    DIR *dir;
    struct dirent *entry;
    size_t prefix_len;

    if ((root_dir == NULL) || (entry_prefix == NULL) ||
        (attr_name == NULL) || (expected_value == NULL) ||
        (expected_value[0] == '\0')) {
        errno = EINVAL;
        return -1;
    }

    dir = opendir(root_dir);
    if (dir == NULL) {
        return -1;
    }

    prefix_len = strlen(entry_prefix);
    while ((entry = readdir(dir)) != NULL) {
        char candidate_dir[TEMP_SCAN_PATH_SIZE] = {0};
        char attr_path[TEMP_ATTR_PATH_SIZE] = {0};
        char attr_value[TEMPERATURE_NAME_LENGTH] = {0};

        if (strncmp(entry->d_name, entry_prefix, prefix_len) != 0) {
            continue;
        }

        if (!safe_sprintf(candidate_dir, sizeof(candidate_dir),
                          "%s/%s", root_dir, entry->d_name)) {
            continue;
        }

        if (!temperature_dir_exists(candidate_dir)) {
            continue;
        }

        if (!safe_sprintf(attr_path, sizeof(attr_path),
                          "%s/%s", candidate_dir, attr_name)) {
            continue;
        }

        if (temperature_read_text(attr_path, attr_value, sizeof(attr_value)) != 0) {
            continue;
        }

        if (safe_string_compare(attr_value, expected_value)) {
            if (safe_string_copy(matched_dir, candidate_dir, matched_dir_size) >=
                matched_dir_size) {
                closedir(dir);
                errno = ENAMETOOLONG;
                return -1;
            }
            closedir(dir);
            return 0;
        }
    }

    closedir(dir);
    errno = ENOENT;
    return -1;
}

static int32_t temperature_configure_hwmon(temperature_device_context_t *ctx,
                                           const temperature_configuration_t *config) {
    const char *root = (config->hwmon_root[0] != '\0')
                           ? config->hwmon_root
                           : TEMP_HWMON_SYSFS_ROOT;
    char hwmon_dir[TEMP_SCAN_PATH_SIZE] = {0};
    char attr_path[TEMP_ATTR_PATH_SIZE] = {0};
    uint32_t channel = (config->channel > 0U) ? config->channel : TEMP_DEFAULT_CHANNEL;

    if (config->hwmon_path[0] != '\0') {
        if (temperature_resolve_path(config->hwmon_path, root,
                                     hwmon_dir, sizeof(hwmon_dir)) != 0) {
            return -1;
        }
    } else if (config->sensor_name[0] != '\0') {
        if (temperature_find_by_attr(root, "hwmon", "name",
                                     config->sensor_name,
                                     hwmon_dir, sizeof(hwmon_dir)) != 0) {
            return -1;
        }
    } else {
        errno = EINVAL;
        return -1;
    }

    if (!temperature_dir_exists(hwmon_dir)) {
        errno = ENOENT;
        return -1;
    }

    if (!safe_sprintf(ctx->input_path, sizeof(ctx->input_path),
                      "%s/temp%u_input", hwmon_dir, channel)) {
        errno = ENAMETOOLONG;
        return -1;
    }

    if (!temperature_file_exists(ctx->input_path)) {
        errno = ENOENT;
        return -1;
    }

    if (safe_sprintf(attr_path, sizeof(attr_path),
                     "%s/temp%u_label", hwmon_dir, channel) &&
        (temperature_read_text(attr_path, ctx->label, sizeof(ctx->label)) == 0)) {
        return 0;
    }

    if (safe_sprintf(attr_path, sizeof(attr_path), "%s/name", hwmon_dir) &&
        (temperature_read_text(attr_path, ctx->label, sizeof(ctx->label)) == 0)) {
        return 0;
    }

    safe_string_copy(ctx->label, config->sensor_name, sizeof(ctx->label));
    return 0;
}

static int32_t temperature_configure_thermal(temperature_device_context_t *ctx,
                                             const temperature_configuration_t *config) {
    const char *root = (config->thermal_root[0] != '\0')
                           ? config->thermal_root
                           : TEMP_THERMAL_SYSFS_ROOT;
    char zone_dir[TEMP_SCAN_PATH_SIZE] = {0};
    char type_path[TEMP_ATTR_PATH_SIZE] = {0};

    if (config->thermal_zone[0] != '\0') {
        if (temperature_resolve_path(config->thermal_zone, root,
                                     zone_dir, sizeof(zone_dir)) != 0) {
            return -1;
        }
    } else if (config->thermal_type[0] != '\0') {
        if (temperature_find_by_attr(root, "thermal_zone", "type",
                                     config->thermal_type,
                                     zone_dir, sizeof(zone_dir)) != 0) {
            return -1;
        }
    } else {
        errno = EINVAL;
        return -1;
    }

    if (!temperature_dir_exists(zone_dir)) {
        errno = ENOENT;
        return -1;
    }

    if (!safe_sprintf(ctx->input_path, sizeof(ctx->input_path),
                      "%s/temp", zone_dir)) {
        errno = ENAMETOOLONG;
        return -1;
    }

    if (!temperature_file_exists(ctx->input_path)) {
        errno = ENOENT;
        return -1;
    }

    if (safe_sprintf(type_path, sizeof(type_path), "%s/type", zone_dir) &&
        (temperature_read_text(type_path, ctx->label, sizeof(ctx->label)) == 0)) {
        return 0;
    }

    safe_string_copy(ctx->label, config->thermal_type, sizeof(ctx->label));
    return 0;
}

static temperature_backend_t temperature_select_backend(
        const temperature_configuration_t *config) {
    if (config->backend != TEMPERATURE_BACKEND_AUTO) {
        return config->backend;
    }

    if ((config->thermal_zone[0] != '\0') ||
        (config->thermal_type[0] != '\0')) {
        return TEMPERATURE_BACKEND_THERMAL;
    }

    if ((config->hwmon_path[0] != '\0') ||
        (config->sensor_name[0] != '\0')) {
        return TEMPERATURE_BACKEND_HWMON;
    }

    return TEMPERATURE_BACKEND_AUTO;
}

int32_t temperature_device_open(void *plugin_private_data,
                                void **device_private_data) {
    temperature_device_context_t *context;

    (void)plugin_private_data;

    if (device_private_data == NULL) {
        return -1;
    }

    context = calloc(1, sizeof(*context));
    if (context == NULL) {
        return -1;
    }

    *device_private_data = context;
    return 0;
}

int32_t temperature_device_close(void *device_private_data) {
    if (device_private_data == NULL) {
        return -1;
    }

    free(device_private_data);
    return 0;
}

int32_t temperature_device_control(void *device_private_data,
                                   uint32_t command,
                                   void *argument) {
    temperature_device_context_t *context = device_private_data;

    if ((context == NULL) || (argument == NULL)) {
        errno = EINVAL;
        return -1;
    }

    if (command == TEMPERATURE_COMMAND_SET_CONFIGURATION) {
        const temperature_configuration_t *config = argument;
        temperature_backend_t selected = temperature_select_backend(config);
        int32_t status;

        memset(context, 0, sizeof(*context));
        memcpy(&context->configuration, config, sizeof(context->configuration));
        context->active_backend = selected;

        if (selected == TEMPERATURE_BACKEND_HWMON) {
            status = temperature_configure_hwmon(context, config);
        } else if (selected == TEMPERATURE_BACKEND_THERMAL) {
            status = temperature_configure_thermal(context, config);
        } else {
            errno = EINVAL;
            return -1;
        }

        if (status != 0) {
            return -1;
        }

        context->configured = true;
        return 0;
    }

    if (command == TEMPERATURE_COMMAND_READ) {
        temperature_reading_t *reading = argument;
        int64_t millidegrees = 0;

        if (!context->configured || (context->input_path[0] == '\0')) {
            errno = EINVAL;
            return -1;
        }

        if (temperature_read_i64(context->input_path, &millidegrees) != 0) {
            return -1;
        }

        memset(reading, 0, sizeof(*reading));
        reading->backend = context->active_backend;
        reading->millidegrees = millidegrees;
        reading->celsius = (double)millidegrees / 1000.0;
        safe_string_copy(reading->source_path, context->input_path,
                         sizeof(reading->source_path));
        safe_string_copy(reading->label, context->label, sizeof(reading->label));
        return 0;
    }

    errno = EINVAL;
    return -1;
}

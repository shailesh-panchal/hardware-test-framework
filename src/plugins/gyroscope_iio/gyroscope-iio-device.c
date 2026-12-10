#include "gyroscope-iio-device.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gyroscope-hal.h"

#define GYROSCOPE_COMMAND_SET_CONFIGURATION 0U
#define GYROSCOPE_COMMAND_READ_SAMPLE       1U
#define GYROSCOPE_RAD_TO_DEG                 57.29577951308232

typedef struct {
    gyroscope_configuration_t configuration;
} gyroscope_iio_context_t;

int32_t gyroscope_iio_device_open(void *plugin_private_data,
                                  void **device_private_data) {
    gyroscope_iio_context_t *context;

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

int32_t gyroscope_iio_device_close(void *device_private_data) {
    if (device_private_data == NULL) {
        return -1;
    }

    free(device_private_data);
    return 0;
}

static int32_t gyroscope_iio_read_text(const char *path,
                                       char *buffer,
                                       size_t buffer_size) {
    FILE *file;

    if ((path == NULL) || (buffer == NULL) || (buffer_size == 0U)) {
        return -1;
    }

    file = fopen(path, "r");
    if (file == NULL) {
        return -1;
    }

    if (fgets(buffer, (int)buffer_size, file) == NULL) {
        fclose(file);
        return -1;
    }

    fclose(file);
    buffer[strcspn(buffer, "\r\n")] = '\0';
    return 0;
}

static int32_t gyroscope_iio_read_double(const char *path, double *value) {
    char text[128] = {0};
    char *end = NULL;

    if (gyroscope_iio_read_text(path, text, sizeof(text)) != 0) {
        return -1;
    }

    *value = strtod(text, &end);
    if ((end == text) || (*value != *value)) {
        return -1;
    }

    return 0;
}

static int32_t gyroscope_iio_read_long(const char *path, long *value) {
    char text[128] = {0};
    char *end = NULL;

    if (gyroscope_iio_read_text(path, text, sizeof(text)) != 0) {
        return -1;
    }

    *value = strtol(text, &end, 10);
    if (end == text) {
        return -1;
    }

    return 0;
}

static int32_t gyroscope_iio_build_path(char *path,
                                        size_t path_size,
                                        const char *device_path,
                                        const char *attribute) {
    int written = snprintf(path, path_size, "%s/%s", device_path, attribute);

    if ((written < 0) || ((size_t)written >= path_size)) {
        return -1;
    }

    return 0;
}

static int32_t gyroscope_iio_read_scale(const gyroscope_configuration_t *configuration,
                                        const char *axis,
                                        double *scale) {
    char path[512] = {0};
    char fallback[512] = {0};

    if (gyroscope_iio_build_path(path, sizeof(path),
                                 configuration->iio_device_path,
                                 axis) != 0) {
        return -1;
    }

    if (gyroscope_iio_read_double(path, scale) == 0) {
        return 0;
    }

    if (gyroscope_iio_build_path(fallback, sizeof(fallback),
                                 configuration->iio_device_path,
                                 "in_anglvel_scale") != 0) {
        return -1;
    }

    return gyroscope_iio_read_double(fallback, scale);
}

static double gyroscope_iio_normalize_scale(const gyroscope_configuration_t *configuration,
                                            double scale) {
    if ((configuration->scale_unit[0] == '\0') ||
        strcmp(configuration->scale_unit, "rad_per_second") == 0 ||
        strcmp(configuration->scale_unit, "radian_per_second") == 0 ||
        strcmp(configuration->scale_unit, "rad/s") == 0) {
        return scale * GYROSCOPE_RAD_TO_DEG;
    }

    return scale;
}

int32_t gyroscope_iio_device_control(void *device_private_data,
                                     uint32_t command,
                                     void *argument) {
    gyroscope_iio_context_t *context = device_private_data;

    if ((context == NULL) || (argument == NULL)) {
        return -1;
    }

    if (command == GYROSCOPE_COMMAND_SET_CONFIGURATION) {
        gyroscope_configuration_t *configuration = argument;
        char path[512] = {0};
        char name[128] = {0};

        if (configuration->iio_device_path[0] == '\0') {
            errno = EINVAL;
            return -1;
        }

        memcpy(&context->configuration, configuration,
               sizeof(context->configuration));

        if (gyroscope_iio_build_path(path, sizeof(path),
                                     configuration->iio_device_path,
                                     "name") != 0 ||
            gyroscope_iio_read_text(path, name, sizeof(name)) != 0) {
            return -1;
        }

        if ((configuration->sampling_frequency > 0.0) &&
            (gyroscope_iio_build_path(path, sizeof(path),
                                      configuration->iio_device_path,
                                      "sampling_frequency") == 0)) {
            FILE *file = fopen(path, "w");
            if (file != NULL) {
                fprintf(file, "%.6f", configuration->sampling_frequency);
                fclose(file);
            }
        }

        for (uint32_t index = 0; index < 3U; index++) {
            char scale_attribute[64] = {0};
            char attribute_path[512] = {0};
            const char *axis = (index == 0U) ? "x" :
                               ((index == 1U) ? "y" : "z");
            snprintf(scale_attribute, sizeof(scale_attribute),
                     "in_anglvel_%s_raw", axis);

            if (gyroscope_iio_build_path(attribute_path, sizeof(attribute_path),
                                         configuration->iio_device_path,
                                         scale_attribute) != 0) {
                return -1;
            }

            {
                FILE *file = fopen(attribute_path, "r");
                if (file == NULL) {
                    return -1;
                }
                fclose(file);
            }
        }

        return 0;
    }

    if (command == GYROSCOPE_COMMAND_READ_SAMPLE) {
        gyroscope_axes_t *axes = argument;
        const char *axis_names[] = {"x", "y", "z"};
        double *axis_values[] = {&axes->x, &axes->y, &axes->z};
        int32_t *axis_signs[] = {&context->configuration.axis_sign_x,
                                 &context->configuration.axis_sign_y,
                                 &context->configuration.axis_sign_z};

        for (uint32_t index = 0; index < 3U; index++) {
            char raw_attribute[64] = {0};
            char scale_attribute[64] = {0};
            char raw_path[512] = {0};
            long raw = 0;
            double scale = 0.0;

            snprintf(raw_attribute, sizeof(raw_attribute),
                     "in_anglvel_%s_raw", axis_names[index]);
            snprintf(scale_attribute, sizeof(scale_attribute),
                     "in_anglvel_%s_scale", axis_names[index]);

            if (gyroscope_iio_build_path(raw_path, sizeof(raw_path),
                                         context->configuration.iio_device_path,
                                         raw_attribute) != 0 ||
                gyroscope_iio_read_long(raw_path, &raw) != 0) {
                return -1;
            }

            if (gyroscope_iio_read_scale(&context->configuration,
                                         scale_attribute, &scale) != 0) {
                return -1;
            }

            scale = gyroscope_iio_normalize_scale(&context->configuration,
                                                  scale);
            *axis_values[index] = ((double)raw * scale) *
                                  (*axis_signs[index] == 0 ? 1 :
                                   *axis_signs[index]);
        }

        return 0;
    }

    errno = EINVAL;
    return -1;
}

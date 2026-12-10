#ifndef GYROSCOPE_HAL_H
#define GYROSCOPE_HAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "plugin.h"

#define GYROSCOPE_COMPATIBLE_LENGTH 64
#define GYROSCOPE_IIO_PATH_LENGTH 256
#define GYROSCOPE_IIO_UNIT_LENGTH 32

typedef struct {
    char iio_device_path[GYROSCOPE_IIO_PATH_LENGTH];
    char compatible[GYROSCOPE_COMPATIBLE_LENGTH];
    char scale_unit[GYROSCOPE_IIO_UNIT_LENGTH];
    double sampling_frequency;
    int32_t axis_sign_x;
    int32_t axis_sign_y;
    int32_t axis_sign_z;
    uint32_t stationary_samples;
    uint32_t sample_interval_ms;
    double max_noise_dps;
    double max_absolute_dps;
} gyroscope_configuration_t;

typedef struct {
    double x;
    double y;
    double z;
} gyroscope_axes_t;

typedef struct gyroscope_handle gyroscope_handle_t;

gyroscope_handle_t *gyroscope_hal_open(plugin_t *plugin);
int32_t gyroscope_hal_close(gyroscope_handle_t *handle);
int32_t gyroscope_hal_configure(gyroscope_handle_t *handle,
                                const gyroscope_configuration_t *configuration);
int32_t gyroscope_hal_read(gyroscope_handle_t *handle, gyroscope_axes_t *axes);

#ifdef __cplusplus
}
#endif

#endif /* GYROSCOPE_HAL_H */

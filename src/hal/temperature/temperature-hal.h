#ifndef TEMPERATURE_HAL_H
#define TEMPERATURE_HAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "plugin.h"

#define TEMPERATURE_PATH_LENGTH 256
#define TEMPERATURE_NAME_LENGTH 64

/**
 * @brief Supported Linux temperature sysfs backends.
 */
typedef enum {
    TEMPERATURE_BACKEND_AUTO = 0,
    TEMPERATURE_BACKEND_HWMON,
    TEMPERATURE_BACKEND_THERMAL
} temperature_backend_t;

/**
 * @brief Temperature control commands dispatched through plugin_ops_t::control.
 */
typedef enum {
    TEMPERATURE_COMMAND_SET_CONFIGURATION = 0,
    TEMPERATURE_COMMAND_READ
} temperature_command_t;

/**
 * @brief Temperature sensor configuration parameters.
 */
typedef struct {
    temperature_backend_t backend;
    char hwmon_path[TEMPERATURE_PATH_LENGTH];
    char hwmon_root[TEMPERATURE_PATH_LENGTH];
    char sensor_name[TEMPERATURE_NAME_LENGTH];
    uint32_t channel;
    char thermal_zone[TEMPERATURE_PATH_LENGTH];
    char thermal_root[TEMPERATURE_PATH_LENGTH];
    char thermal_type[TEMPERATURE_NAME_LENGTH];
    uint32_t samples;
    uint32_t sample_interval_ms;
    double min_temp_c;
    double max_temp_c;
    double max_spread_c;
} temperature_configuration_t;

/**
 * @brief Temperature reading returned by temperature_hal_read().
 */
typedef struct {
    temperature_backend_t backend;
    double celsius;
    int64_t millidegrees;
    char source_path[TEMPERATURE_PATH_LENGTH];
    char label[TEMPERATURE_NAME_LENGTH];
} temperature_reading_t;

typedef struct temperature_handle temperature_handle_t;

temperature_handle_t *temperature_hal_open(plugin_t *plugin);
int32_t temperature_hal_close(temperature_handle_t *handle);
int32_t temperature_hal_configure(temperature_handle_t *handle,
                                  const temperature_configuration_t *configuration);
int32_t temperature_hal_read(temperature_handle_t *handle,
                             temperature_reading_t *reading);

#ifdef __cplusplus
}
#endif

#endif /* TEMPERATURE_HAL_H */

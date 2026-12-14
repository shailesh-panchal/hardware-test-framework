#include "plugin-manager.h"
#include "dm.h"
#include "validation-runtime.h"
#include "safe_string.h"
#include "logger.h"
#include <errno.h>
#include <string.h>

/*---------------------------------------------------------------------------
 * Public Functions
 *---------------------------------------------------------------------------*/
typedef struct {
    runtime_manager_t *runtime;
}validation_runtime_context_t;

static validation_runtime_context_t validation_runtime_context = {
    .runtime = NULL
};
int32_t validation_runtime_init(runtime_manager_t *runtime){
    if(runtime == NULL) {
        return -1;
    }
    validation_runtime_context.runtime = runtime;

    return 0;
}

int32_t validation_runtime_deinit(void)
{
    return 0;
}

gpio_handle_t *validation_runtime_open_gpio(const char *device_name,gpio_configuration_t *configuration) {

    Device_t device = {0};
    plugin_t *plugin = NULL;
    gpio_handle_t *gpio = NULL;
    device_manager_t *dm = NULL;

    if ((validation_runtime_context.runtime == NULL) || (device_name == NULL) || (configuration == NULL)) {
    
        return NULL;
    }

    dm = runtime_manager_get_device_manager(validation_runtime_context.runtime);
    if(dm == NULL) {
        return NULL;
    }
    /*
     * Resolve device information.
     */
    if(0 != device_manager_get_device_by_name(dm,device_name, &device)){
        return NULL;
    }

    plugin_manager_t* plugin_manager = runtime_manager_get_plugin_manager(validation_runtime_context.runtime);
    if(plugin_manager == NULL) {
        return NULL;
    }
    /*
     * Resolve plugin.
     */
    plugin = plugin_manager_get(plugin_manager,(const char *)device.binding.plugin);
    if (plugin == NULL) {
        return NULL;
    }

    /* Get the GPIO configuration from the device binding.
     * If caller pre-populated configuration->lines_count (>0), preserve existing lines.
     */
    uint32_t line_index = configuration->lines_count;
    uint32_t chip_index = 0;
    uint32_t direction_index = 0;
    uint32_t active_low_index = 0;

    for(uint32_t index = 0; index < device.binding.configuration.parameter_count; index++) {
        if(strcmp(device.binding.configuration.parameters[index].key,"chip") == 0) {
            if (configuration->chip[0] == '\0') {
                safe_string_copy(configuration->chip, device.binding.configuration.parameters[index].value.string_value, CONFIG_KEY_LENGTH - 1);
            }
        }
        else if(strcmp(device.binding.configuration.parameters[index].key,"line") == 0) {
            if (line_index < GPIO_MAX_LINES) {
                configuration->lines[line_index] = device.binding.configuration.parameters[index].value.int_value;
                if (configuration->lines_chip[line_index][0] == '\0' && configuration->chip[0] != '\0') {
                    safe_string_copy(configuration->lines_chip[line_index], configuration->chip, CONFIG_KEY_LENGTH - 1);
                }
                line_index++;
            }
        }
        else if(strcmp(device.binding.configuration.parameters[index].key,"line_chip") == 0) {
            if (chip_index < GPIO_MAX_LINES) {
                safe_string_copy(configuration->lines_chip[chip_index], device.binding.configuration.parameters[index].value.string_value,
                    CONFIG_KEY_LENGTH - 1);
                chip_index++;
            }
        }
        else if(strcmp(device.binding.configuration.parameters[index].key,"direction") == 0) {
            if (direction_index < GPIO_MAX_LINES) {
                configuration->directions[direction_index] = (gpio_direction_t)device.binding.configuration.parameters[index].value.int_value;
                if (direction_index == 0) {
                    configuration->direction = configuration->directions[0];
                }
                direction_index++;
            }
        }
        else if(strcmp(device.binding.configuration.parameters[index].key,"active_low") == 0) {
            if (active_low_index < GPIO_MAX_LINES) {
                configuration->active_low_lines[active_low_index] = device.binding.configuration.parameters[index].value.bool_value;
                if (active_low_index == 0) {
                    configuration->active_low = configuration->active_low_lines[0];
                }
                active_low_index++;
            }
        }
    }

    if (line_index > configuration->lines_count) {
        configuration->lines_count = line_index;
    }
    configuration->directions_count = direction_index;
    configuration->active_low_count = active_low_index;

    if (configuration->lines_count == 0 && configuration->chip[0] != '\0') {
        configuration->lines[0] = configuration->line;
        configuration->lines_count = 1;
    }

    if (configuration->lines_count > 0) {
        configuration->line = configuration->lines[0];
    }

    if (configuration->lines_count > 0 && configuration->lines_chip[0][0] == '\0') {
        for (uint32_t i = 0; i < configuration->lines_count; ++i) {
            safe_string_copy(configuration->lines_chip[i], configuration->chip, CONFIG_KEY_LENGTH - 1);
        }
    }

    if (configuration->directions_count == 0 && configuration->lines_count > 0) {
        configuration->directions[0] = configuration->direction;
        configuration->directions_count = 1;
    }

    if (configuration->active_low_count == 0 && configuration->lines_count > 0) {
        configuration->active_low_lines[0] = configuration->active_low;
        configuration->active_low_count = 1;
    }

    /*
     * Create HAL.
     */
    gpio = gpio_hal_open(plugin);

    if (gpio == NULL) {
        return NULL;
    }
    return gpio;
}

int32_t validation_runtime_close_gpio(
        gpio_handle_t *handle)
{
    return gpio_hal_close(handle);
}

rtc_handle_t *validation_runtime_open_rtc(const char *device_name,
                                          rtc_configuration_t *configuration) {
    Device_t device = {0};
    plugin_t *plugin = NULL;
    rtc_handle_t *rtc = NULL;
    device_manager_t *dm = NULL;

    if ((validation_runtime_context.runtime == NULL) || (device_name == NULL) ||
        (configuration == NULL)) {
        return NULL;
    }

    dm = runtime_manager_get_device_manager(validation_runtime_context.runtime);
    if (dm == NULL) {
        return NULL;
    }
    if (device_manager_get_device_by_name(dm, device_name, &device) != 0) {
        LOG_ERROR("RTC device '%s' is not available in the device manager.", device_name);
        return NULL;
    }

    plugin_manager_t *plugin_manager =
        runtime_manager_get_plugin_manager(validation_runtime_context.runtime);
    if (plugin_manager == NULL) {
        return NULL;
    }

    plugin = plugin_manager_get(plugin_manager, device.binding.plugin);
    if (plugin == NULL) {
        LOG_ERROR("RTC plugin '%s' is not loaded.", device.binding.plugin);
        return NULL;
    }

    for (uint32_t index = 0;
         index < device.binding.configuration.parameter_count; index++) {
        const config_parameter_t *parameter =
            &device.binding.configuration.parameters[index];

        if (strcmp(parameter->key, "device") == 0) {
            safe_string_copy(configuration->device, parameter->value.string_value,
                             sizeof(configuration->device));
        } else if (strcmp(parameter->key, "bus") == 0) {
            (void)parameter;
        } else if (strcmp(parameter->key, "address") == 0) {
            (void)parameter;
        }
    }

    if (configuration->device[0] == '\0') {
        LOG_ERROR("RTC device '%s' has no 'device' configuration.", device_name);
        return NULL;
    }

    rtc = rtc_hal_open(plugin);
    if (rtc == NULL) {
        LOG_ERROR("Failed to open RTC HAL for '%s'.", device_name);
        return NULL;
    }

    if (rtc_hal_configure(rtc, configuration) != 0) {
        LOG_ERROR("Failed to open/configure RTC device '%s': %s.",
                  configuration->device, strerror(errno));
        rtc_hal_close(rtc);
        return NULL;
    }

    return rtc;
}

int32_t validation_runtime_close_rtc(rtc_handle_t *handle) {
    return rtc_hal_close(handle);
}

gyroscope_handle_t *validation_runtime_open_gyroscope(
        const char *device_name,
        gyroscope_configuration_t *configuration) {
    Device_t device = {0};
    plugin_t *plugin = NULL;
    gyroscope_handle_t *gyroscope = NULL;
    device_manager_t *dm = NULL;

    if ((validation_runtime_context.runtime == NULL) ||
        (device_name == NULL) || (configuration == NULL)) {
        return NULL;
    }

    dm = runtime_manager_get_device_manager(validation_runtime_context.runtime);
    if ((dm == NULL) ||
        (device_manager_get_device_by_name(dm, device_name, &device) != 0)) {
        LOG_ERROR("Gyroscope device '%s' is not available.", device_name);
        return NULL;
    }

    plugin_manager_t *plugin_manager =
        runtime_manager_get_plugin_manager(validation_runtime_context.runtime);
    if (plugin_manager == NULL) {
        return NULL;
    }

    plugin = plugin_manager_get(plugin_manager, device.binding.plugin);
    if (plugin == NULL) {
        LOG_ERROR("Gyroscope plugin '%s' is not loaded.", device.binding.plugin);
        return NULL;
    }

    configuration->axis_sign_x = 1;
    configuration->axis_sign_y = 1;
    configuration->axis_sign_z = 1;
    safe_string_copy(configuration->compatible, device.binding.compatible,
                     sizeof(configuration->compatible));

    for (uint32_t index = 0;
         index < device.binding.configuration.parameter_count;
         index++) {
        const config_parameter_t *parameter =
            &device.binding.configuration.parameters[index];

        LOG_INFO("Gyroscope IIO parameter: %s", parameter->key);

        if (strcmp(parameter->key, "iio_device") == 0) {
            safe_string_copy(configuration->iio_device_path,
                             parameter->value.string_value,
                             sizeof(configuration->iio_device_path));
        } else if (strcmp(parameter->key, "iio_device_path") == 0) {
            safe_string_copy(configuration->iio_device_path,
                             parameter->value.string_value,
                             sizeof(configuration->iio_device_path));
        } else if (strcmp(parameter->key, "scale_unit") == 0) {
            safe_string_copy(configuration->scale_unit,
                             parameter->value.string_value,
                             sizeof(configuration->scale_unit));
        } else if (strcmp(parameter->key, "sampling_frequency") == 0) {
            configuration->sampling_frequency = parameter->value.double_value;
        } else if (strcmp(parameter->key, "axis_sign_x") == 0) {
            configuration->axis_sign_x = (int32_t)parameter->value.int_value;
        } else if (strcmp(parameter->key, "axis_sign_y") == 0) {
            configuration->axis_sign_y = (int32_t)parameter->value.int_value;
        } else if (strcmp(parameter->key, "axis_sign_z") == 0) {
            configuration->axis_sign_z = (int32_t)parameter->value.int_value;
        } else if (strcmp(parameter->key, "stationary_samples") == 0) {
            configuration->stationary_samples = parameter->value.int_value;
        } else if (strcmp(parameter->key, "sample_interval_ms") == 0) {
            configuration->sample_interval_ms = parameter->value.int_value;
        } else if (strcmp(parameter->key, "max_noise_dps") == 0) {
            configuration->max_noise_dps = parameter->value.double_value;
        } else if (strcmp(parameter->key, "max_absolute_dps") == 0) {
            configuration->max_absolute_dps = parameter->value.double_value;
        }
    }

    LOG_INFO("Gyroscope IIO parameter count: %u", 
             device.binding.configuration.parameter_count);

    if (configuration->iio_device_path[0] == '\0') {
        LOG_ERROR("Gyroscope device '%s' has no IIO sysfs path configuration.", device_name);
        return NULL;
    }

    if (configuration->axis_sign_x == 0) {
        configuration->axis_sign_x = 1;
    }
    if (configuration->axis_sign_y == 0) {
        configuration->axis_sign_y = 1;
    }
    if (configuration->axis_sign_z == 0) {
        configuration->axis_sign_z = 1;
    }

    gyroscope = gyroscope_hal_open(plugin);
    if (gyroscope == NULL) {
        LOG_ERROR("Failed to open gyroscope HAL for '%s'.", device_name);
        return NULL;
    }

    if (gyroscope_hal_configure(gyroscope, configuration) != 0) {
        LOG_ERROR("Failed to configure gyroscope '%s'.", device_name);
        gyroscope_hal_close(gyroscope);
        return NULL;
    }

    return gyroscope;
}

int32_t validation_runtime_close_gyroscope(gyroscope_handle_t *handle) {
    return gyroscope_hal_close(handle);
}

static pwm_backend_t validation_runtime_parse_pwm_backend(const char *backend_str) {
    if ((backend_str == NULL) || (backend_str[0] == '\0') ||
        safe_string_compare(backend_str, "auto")) {
        return PWM_BACKEND_AUTO;
    }
    if (safe_string_compare(backend_str, "pwm_sysfs") ||
        safe_string_compare(backend_str, "sysfs") ||
        safe_string_compare(backend_str, "pwm")) {
        return PWM_BACKEND_SYSFS;
    }
    if (safe_string_compare(backend_str, "led_class") ||
        safe_string_compare(backend_str, "led") ||
        safe_string_compare(backend_str, "leds")) {
        return PWM_BACKEND_LED_CLASS;
    }
    return PWM_BACKEND_AUTO;
}

pwm_handle_t *validation_runtime_open_pwm(const char *device_name,
                                          pwm_configuration_t *configuration) {
    Device_t device = {0};
    plugin_t *plugin = NULL;
    pwm_handle_t *pwm = NULL;
    device_manager_t *dm = NULL;
    char pending_device[PWM_PATH_LENGTH] = {0};

    if ((validation_runtime_context.runtime == NULL) ||
        (device_name == NULL) || (configuration == NULL)) {
        return NULL;
    }

    dm = runtime_manager_get_device_manager(validation_runtime_context.runtime);
    if ((dm == NULL) ||
        (device_manager_get_device_by_name(dm, device_name, &device) != 0)) {
        LOG_ERROR("PWM device '%s' is not available in the device manager.",
                  device_name);
        return NULL;
    }

    plugin_manager_t *plugin_manager =
        runtime_manager_get_plugin_manager(validation_runtime_context.runtime);
    if (plugin_manager == NULL) {
        return NULL;
    }

    plugin = plugin_manager_get(plugin_manager, device.binding.plugin);
    if (plugin == NULL) {
        LOG_ERROR("PWM plugin '%s' is not loaded.", device.binding.plugin);
        return NULL;
    }

    for (uint32_t index = 0;
         index < device.binding.configuration.parameter_count;
         index++) {
        const config_parameter_t *parameter =
            &device.binding.configuration.parameters[index];

        if (safe_string_compare(parameter->key, "backend")) {
            configuration->backend =
                validation_runtime_parse_pwm_backend(parameter->value.string_value);
        } else if (safe_string_compare(parameter->key, "chip") ||
                   safe_string_compare(parameter->key, "chip_path") ||
                   safe_string_compare(parameter->key, "pwm_chip")) {
            safe_string_copy(configuration->chip_path,
                             parameter->value.string_value,
                             sizeof(configuration->chip_path));
        } else if (safe_string_compare(parameter->key, "led_path") ||
                   safe_string_compare(parameter->key, "led")) {
            safe_string_copy(configuration->led_path,
                             parameter->value.string_value,
                             sizeof(configuration->led_path));
        } else if (safe_string_compare(parameter->key, "device")) {
            safe_string_copy(pending_device,
                             parameter->value.string_value,
                             sizeof(pending_device));
        } else if (safe_string_compare(parameter->key, "channel")) {
            configuration->channel = parameter->value.int_value;
        } else if (safe_string_compare(parameter->key, "period_ns")) {
            configuration->period_ns = parameter->value.int_value;
        } else if (safe_string_compare(parameter->key, "duty_cycle_ns")) {
            configuration->duty_cycle_ns = parameter->value.int_value;
        } else if (safe_string_compare(parameter->key, "duty_percent")) {
            configuration->duty_percent = parameter->value.int_value;
        } else if (safe_string_compare(parameter->key, "max_brightness")) {
            configuration->max_brightness = parameter->value.int_value;
        } else if (safe_string_compare(parameter->key, "step_delay_ms")) {
            configuration->step_delay_ms = parameter->value.int_value;
        } else if (safe_string_compare(parameter->key, "polarity")) {
            if (parameter->type == CONFIG_VALUE_STRING) {
                configuration->polarity =
                    safe_string_compare(parameter->value.string_value, "inversed")
                        ? PWM_POLARITY_INVERSED
                        : PWM_POLARITY_NORMAL;
            } else if (parameter->type == CONFIG_VALUE_INT) {
                configuration->polarity = (parameter->value.int_value != 0U)
                                              ? PWM_POLARITY_INVERSED
                                              : PWM_POLARITY_NORMAL;
            }
        }
    }

    if (pending_device[0] != '\0') {
        if ((configuration->backend == PWM_BACKEND_LED_CLASS) ||
            (strstr(pending_device, "leds") != NULL)) {
            if (configuration->led_path[0] == '\0') {
                safe_string_copy(configuration->led_path, pending_device,
                                 sizeof(configuration->led_path));
            }
        } else if (configuration->chip_path[0] == '\0') {
            safe_string_copy(configuration->chip_path, pending_device,
                             sizeof(configuration->chip_path));
        }
    }

    if ((configuration->chip_path[0] == '\0') &&
        (configuration->led_path[0] == '\0')) {
        LOG_ERROR("PWM device '%s' has neither 'chip' nor 'led_path' configured.",
                  device_name);
        return NULL;
    }

    pwm = pwm_hal_open(plugin);
    if (pwm == NULL) {
        LOG_ERROR("Failed to open PWM HAL for '%s'.", device_name);
        return NULL;
    }

    if (pwm_hal_configure(pwm, configuration) != 0) {
        LOG_ERROR("Failed to configure PWM device '%s': %s.",
                  device_name, strerror(errno));
        pwm_hal_close(pwm);
        return NULL;
    }

    return pwm;
}

int32_t validation_runtime_close_pwm(pwm_handle_t *handle) {
    return pwm_hal_close(handle);
}

static int32_t validation_runtime_resolve_device_plugin(const char *device_name,
                                                        Device_t *device,
                                                        plugin_t **plugin) {
    device_manager_t *dm;
    plugin_manager_t *plugin_manager;

    if ((validation_runtime_context.runtime == NULL) || (device_name == NULL) ||
        (device == NULL) || (plugin == NULL)) {
        return -1;
    }

    dm = runtime_manager_get_device_manager(validation_runtime_context.runtime);
    if ((dm == NULL) ||
        (device_manager_get_device_by_name(dm, device_name, device) != 0)) {
        LOG_ERROR("Device '%s' is not available in the device manager.",
                  device_name);
        return -1;
    }

    plugin_manager =
        runtime_manager_get_plugin_manager(validation_runtime_context.runtime);
    if (plugin_manager == NULL) {
        return -1;
    }

    *plugin = plugin_manager_get(plugin_manager, device->binding.plugin);
    if (*plugin == NULL) {
        LOG_ERROR("Plugin '%s' for device '%s' is not loaded.",
                  device->binding.plugin, device_name);
        return -1;
    }

    return 0;
}

static void validation_runtime_extract_i2c_config(
        const Device_t *device,
        i2c_configuration_t *configuration) {
    for (uint32_t index = 0;
         index < device->binding.configuration.parameter_count;
         index++) {
        const config_parameter_t *parameter =
            &device->binding.configuration.parameters[index];

        if (safe_string_compare(parameter->key, "bus")) {
            safe_string_copy(configuration->bus,
                             parameter->value.string_value,
                             sizeof(configuration->bus));
        } else if (safe_string_compare(parameter->key, "address")) {
            configuration->address = (uint16_t)parameter->value.int_value;
        } else if (safe_string_compare(parameter->key, "frequency_hz")) {
            configuration->frequency_hz = parameter->value.int_value;
        }
    }
}

static i2c_handle_t *validation_runtime_configure_i2c_handle(
        const char *device_name,
        plugin_t *plugin,
        const i2c_configuration_t *configuration) {
    i2c_handle_t *i2c;

    if (configuration->bus[0] == '\0') {
        LOG_ERROR("I2C device '%s' has no 'bus' configured.", device_name);
        return NULL;
    }

    i2c = i2c_hal_open(plugin);
    if (i2c == NULL) {
        LOG_ERROR("Failed to open I2C HAL for '%s'.", device_name);
        return NULL;
    }

    if (i2c_hal_configure(i2c, configuration) != 0) {
        LOG_ERROR("Failed to configure I2C device '%s' (%s @ 0x%02X): %s.",
                  device_name, configuration->bus,
                  (unsigned int)configuration->address, strerror(errno));
        i2c_hal_close(i2c);
        return NULL;
    }

    return i2c;
}

i2c_handle_t *validation_runtime_open_i2c(const char *device_name,
                                          i2c_configuration_t *configuration) {
    Device_t device = {0};
    plugin_t *plugin = NULL;

    if ((device_name == NULL) || (configuration == NULL)) {
        return NULL;
    }

    if (validation_runtime_resolve_device_plugin(device_name, &device,
                                                 &plugin) != 0) {
        return NULL;
    }

    validation_runtime_extract_i2c_config(&device, configuration);
    return validation_runtime_configure_i2c_handle(device_name, plugin,
                                                   configuration);
}

int32_t validation_runtime_close_i2c(i2c_handle_t *handle) {
    return i2c_hal_close(handle);
}

static double validation_runtime_param_double(const config_parameter_t *parameter) {
    if (parameter->type == CONFIG_VALUE_DOUBLE) {
        return parameter->value.double_value;
    }
    if (parameter->type == CONFIG_VALUE_INT) {
        return (double)(int32_t)parameter->value.int_value;
    }
    return 0.0;
}

static temperature_backend_t validation_runtime_parse_temp_backend(
        const char *backend_str) {
    if ((backend_str == NULL) || (backend_str[0] == '\0') ||
        safe_string_compare(backend_str, "auto")) {
        return TEMPERATURE_BACKEND_AUTO;
    }
    if (safe_string_compare(backend_str, "hwmon")) {
        return TEMPERATURE_BACKEND_HWMON;
    }
    if (safe_string_compare(backend_str, "thermal") ||
        safe_string_compare(backend_str, "thermal_zone")) {
        return TEMPERATURE_BACKEND_THERMAL;
    }
    return TEMPERATURE_BACKEND_AUTO;
}

temperature_handle_t *validation_runtime_open_temperature(
        const char *device_name,
        temperature_configuration_t *configuration) {
    Device_t device = {0};
    plugin_t *plugin = NULL;
    temperature_handle_t *temp = NULL;
    char pending_device[TEMPERATURE_PATH_LENGTH] = {0};

    if ((device_name == NULL) || (configuration == NULL)) {
        return NULL;
    }

    if (validation_runtime_resolve_device_plugin(device_name, &device,
                                                 &plugin) != 0) {
        return NULL;
    }

    for (uint32_t index = 0;
         index < device.binding.configuration.parameter_count;
         index++) {
        const config_parameter_t *parameter =
            &device.binding.configuration.parameters[index];

        if (safe_string_compare(parameter->key, "backend")) {
            configuration->backend =
                validation_runtime_parse_temp_backend(parameter->value.string_value);
        } else if (safe_string_compare(parameter->key, "hwmon_path") ||
                   safe_string_compare(parameter->key, "hwmon")) {
            safe_string_copy(configuration->hwmon_path,
                             parameter->value.string_value,
                             sizeof(configuration->hwmon_path));
        } else if (safe_string_compare(parameter->key, "hwmon_root")) {
            safe_string_copy(configuration->hwmon_root,
                             parameter->value.string_value,
                             sizeof(configuration->hwmon_root));
        } else if (safe_string_compare(parameter->key, "sensor_name") ||
                   safe_string_compare(parameter->key, "name")) {
            safe_string_copy(configuration->sensor_name,
                             parameter->value.string_value,
                             sizeof(configuration->sensor_name));
        } else if (safe_string_compare(parameter->key, "channel")) {
            configuration->channel = parameter->value.int_value;
        } else if (safe_string_compare(parameter->key, "thermal_zone") ||
                   safe_string_compare(parameter->key, "zone")) {
            safe_string_copy(configuration->thermal_zone,
                             parameter->value.string_value,
                             sizeof(configuration->thermal_zone));
        } else if (safe_string_compare(parameter->key, "thermal_root")) {
            safe_string_copy(configuration->thermal_root,
                             parameter->value.string_value,
                             sizeof(configuration->thermal_root));
        } else if (safe_string_compare(parameter->key, "thermal_type") ||
                   safe_string_compare(parameter->key, "type")) {
            safe_string_copy(configuration->thermal_type,
                             parameter->value.string_value,
                             sizeof(configuration->thermal_type));
        } else if (safe_string_compare(parameter->key, "device")) {
            safe_string_copy(pending_device,
                             parameter->value.string_value,
                             sizeof(pending_device));
        } else if (safe_string_compare(parameter->key, "samples")) {
            configuration->samples = parameter->value.int_value;
        } else if (safe_string_compare(parameter->key, "sample_interval_ms")) {
            configuration->sample_interval_ms = parameter->value.int_value;
        } else if (safe_string_compare(parameter->key, "min_temp_c")) {
            configuration->min_temp_c = validation_runtime_param_double(parameter);
        } else if (safe_string_compare(parameter->key, "max_temp_c")) {
            configuration->max_temp_c = validation_runtime_param_double(parameter);
        } else if (safe_string_compare(parameter->key, "max_spread_c")) {
            configuration->max_spread_c = validation_runtime_param_double(parameter);
        }
    }

    if (pending_device[0] != '\0') {
        if ((configuration->backend == TEMPERATURE_BACKEND_THERMAL) ||
            (strstr(pending_device, "thermal") != NULL)) {
            if (configuration->thermal_zone[0] == '\0') {
                safe_string_copy(configuration->thermal_zone, pending_device,
                                 sizeof(configuration->thermal_zone));
            }
        } else if (configuration->hwmon_path[0] == '\0') {
            safe_string_copy(configuration->hwmon_path, pending_device,
                             sizeof(configuration->hwmon_path));
        }
    }

    if ((configuration->backend != TEMPERATURE_BACKEND_THERMAL) &&
        (configuration->hwmon_path[0] == '\0') &&
        (configuration->sensor_name[0] == '\0') &&
        (configuration->thermal_zone[0] == '\0') &&
        (configuration->thermal_type[0] == '\0') &&
        (device.binding.compatible[0] != '\0')) {
        safe_string_copy(configuration->sensor_name, device.binding.compatible,
                         sizeof(configuration->sensor_name));
    }

    temp = temperature_hal_open(plugin);
    if (temp == NULL) {
        LOG_ERROR("Failed to open temperature HAL for '%s'.", device_name);
        return NULL;
    }

    if (temperature_hal_configure(temp, configuration) != 0) {
        LOG_ERROR("Failed to configure temperature device '%s': %s.",
                  device_name, strerror(errno));
        temperature_hal_close(temp);
        return NULL;
    }

    return temp;
}

int32_t validation_runtime_close_temperature(temperature_handle_t *handle) {
    return temperature_hal_close(handle);
}
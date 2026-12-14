#ifndef VALIDATION_RUNTIME_H
#define VALIDATION_RUNTIME_H

#ifdef __cplusplus
extern "C" {
#endif

#include "gpio-hal.h"
#include "rtc-hal.h"
#include "gyroscope-hal.h"
#include "pwm-hal.h"
#include "i2c-hal.h"
#include "temperature-hal.h"
#include "runtime.h"

/**
 * @brief Initialize validation runtime.
 *
 * Called once by runtime_init().
 *
 * @return Status.
 */
int32_t validation_runtime_init(runtime_manager_t *runtime);

/**
 * @brief Deinitialize validation runtime.
 *
 * @return Status.
 */
int32_t validation_runtime_deinit(void);

/**
 * @brief Open GPIO device.
 *
 * @param[in] device_name
 * Device name from function.json/platform.json.
 *
 * Example:
 *
 * status_led
 * reset_button
 *
 * @return GPIO handle.
 */
gpio_handle_t *validation_runtime_open_gpio(
        const char *device_name,
        gpio_configuration_t *configuration);

/**
 * @brief Close GPIO device.
 *
 * @param[in] handle
 *
 * @return Status.
 */
int32_t validation_runtime_close_gpio(
        gpio_handle_t *handle);

rtc_handle_t *validation_runtime_open_rtc(
        const char *device_name,
        rtc_configuration_t *configuration);

int32_t validation_runtime_close_rtc(
        rtc_handle_t *handle);

gyroscope_handle_t *validation_runtime_open_gyroscope(
        const char *device_name,
        gyroscope_configuration_t *configuration);

int32_t validation_runtime_close_gyroscope(
        gyroscope_handle_t *handle);

pwm_handle_t *validation_runtime_open_pwm(
        const char *device_name,
        pwm_configuration_t *configuration);

int32_t validation_runtime_close_pwm(
        pwm_handle_t *handle);

i2c_handle_t *validation_runtime_open_i2c(
        const char *device_name,
        i2c_configuration_t *configuration);

int32_t validation_runtime_close_i2c(
        i2c_handle_t *handle);

temperature_handle_t *validation_runtime_open_temperature(
        const char *device_name,
        temperature_configuration_t *configuration);

int32_t validation_runtime_close_temperature(
        temperature_handle_t *handle);

#ifdef __cplusplus
}
#endif

#endif
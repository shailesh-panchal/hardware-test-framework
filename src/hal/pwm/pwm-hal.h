#ifndef PWM_HAL_H
#define PWM_HAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "plugin.h"

#define PWM_PATH_LENGTH 256

/**
 * @brief Supported Linux PWM/LED sysfs backends.
 */
typedef enum {
    PWM_BACKEND_AUTO = 0,
    PWM_BACKEND_SYSFS,
    PWM_BACKEND_LED_CLASS
} pwm_backend_t;

/**
 * @brief PWM output polarity.
 */
typedef enum {
    PWM_POLARITY_NORMAL = 0,
    PWM_POLARITY_INVERSED
} pwm_polarity_t;

/**
 * @brief PWM control commands dispatched through plugin_ops_t::control.
 */
typedef enum {
    PWM_COMMAND_SET_CONFIGURATION = 0,
    PWM_COMMAND_SET_PERIOD,
    PWM_COMMAND_SET_DUTY_CYCLE,
    PWM_COMMAND_SET_DUTY_PERCENT,
    PWM_COMMAND_SET_POLARITY,
    PWM_COMMAND_ENABLE,
    PWM_COMMAND_DISABLE,
    PWM_COMMAND_GET_STATE
} pwm_command_t;

/**
 * @brief PWM / PWM-LED configuration parameters.
 */
typedef struct {
    pwm_backend_t backend;
    char chip_path[PWM_PATH_LENGTH];
    uint32_t channel;
    uint32_t period_ns;
    uint32_t duty_cycle_ns;
    uint32_t duty_percent;
    pwm_polarity_t polarity;
    char led_path[PWM_PATH_LENGTH];
    uint32_t max_brightness;
    uint32_t step_delay_ms;
} pwm_configuration_t;

/**
 * @brief Readback state of a configured PWM or LED class device.
 */
typedef struct {
    pwm_backend_t backend;
    uint32_t period_ns;
    uint32_t duty_cycle_ns;
    uint32_t duty_percent;
    uint32_t brightness;
    uint32_t max_brightness;
    pwm_polarity_t polarity;
    bool enabled;
} pwm_state_t;

typedef struct pwm_handle pwm_handle_t;

pwm_handle_t *pwm_hal_open(plugin_t *plugin);
int32_t pwm_hal_close(pwm_handle_t *handle);
int32_t pwm_hal_configure(pwm_handle_t *handle,
                          const pwm_configuration_t *configuration);
int32_t pwm_hal_set_period(pwm_handle_t *handle, uint32_t period_ns);
int32_t pwm_hal_set_duty_cycle(pwm_handle_t *handle, uint32_t duty_cycle_ns);
int32_t pwm_hal_set_duty_percent(pwm_handle_t *handle, uint32_t percent);
int32_t pwm_hal_set_polarity(pwm_handle_t *handle, pwm_polarity_t polarity);
int32_t pwm_hal_enable(pwm_handle_t *handle, bool enable);
int32_t pwm_hal_get_state(pwm_handle_t *handle, pwm_state_t *state);

#ifdef __cplusplus
}
#endif

#endif /* PWM_HAL_H */

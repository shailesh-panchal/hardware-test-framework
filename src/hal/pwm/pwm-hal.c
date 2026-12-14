#include <stdlib.h>

#include "pwm-hal.h"

struct pwm_handle {
    plugin_t *plugin;
    void *device_private_data;
};

static int32_t pwm_hal_control(pwm_handle_t *handle,
                               pwm_command_t command,
                               void *argument) {
    if ((handle == NULL) || (handle->plugin == NULL) ||
        (handle->plugin->ops == NULL) ||
        (handle->plugin->ops->control == NULL)) {
        return -1;
    }

    return handle->plugin->ops->control(handle->device_private_data,
                                        (uint32_t)command,
                                        argument);
}

pwm_handle_t *pwm_hal_open(plugin_t *plugin) {
    pwm_handle_t *handle;

    if ((plugin == NULL) || (plugin->ops == NULL) ||
        (plugin->ops->open == NULL)) {
        return NULL;
    }

    handle = calloc(1, sizeof(*handle));
    if (handle == NULL) {
        return NULL;
    }

    handle->plugin = plugin;
    if (plugin->ops->open(plugin->private_data,
                          &handle->device_private_data) != 0) {
        free(handle);
        return NULL;
    }

    return handle;
}

int32_t pwm_hal_close(pwm_handle_t *handle) {
    if (handle == NULL) {
        return -1;
    }

    if ((handle->plugin != NULL) && (handle->plugin->ops != NULL) &&
        (handle->plugin->ops->close != NULL)) {
        handle->plugin->ops->close(handle->device_private_data);
    }

    free(handle);
    return 0;
}

int32_t pwm_hal_configure(pwm_handle_t *handle,
                          const pwm_configuration_t *configuration) {
    if (configuration == NULL) {
        return -1;
    }

    return pwm_hal_control(handle,
                           PWM_COMMAND_SET_CONFIGURATION,
                           (void *)configuration);
}

int32_t pwm_hal_set_period(pwm_handle_t *handle, uint32_t period_ns) {
    return pwm_hal_control(handle, PWM_COMMAND_SET_PERIOD, &period_ns);
}

int32_t pwm_hal_set_duty_cycle(pwm_handle_t *handle, uint32_t duty_cycle_ns) {
    return pwm_hal_control(handle, PWM_COMMAND_SET_DUTY_CYCLE, &duty_cycle_ns);
}

int32_t pwm_hal_set_duty_percent(pwm_handle_t *handle, uint32_t percent) {
    if (percent > 100U) {
        return -1;
    }

    return pwm_hal_control(handle, PWM_COMMAND_SET_DUTY_PERCENT, &percent);
}

int32_t pwm_hal_set_polarity(pwm_handle_t *handle, pwm_polarity_t polarity) {
    return pwm_hal_control(handle, PWM_COMMAND_SET_POLARITY, &polarity);
}

int32_t pwm_hal_enable(pwm_handle_t *handle, bool enable) {
    uint32_t value = enable ? 1U : 0U;

    return pwm_hal_control(handle,
                           enable ? PWM_COMMAND_ENABLE : PWM_COMMAND_DISABLE,
                           &value);
}

int32_t pwm_hal_get_state(pwm_handle_t *handle, pwm_state_t *state) {
    if (state == NULL) {
        return -1;
    }

    return pwm_hal_control(handle, PWM_COMMAND_GET_STATE, state);
}

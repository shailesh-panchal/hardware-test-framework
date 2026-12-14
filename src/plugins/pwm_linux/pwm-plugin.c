#include "pwm-plugin.h"

#include "pwm-device.h"

static plugin_ops_t pwm_plugin_ops = {
    .name = "pwm_linux",
    .version = "1.0.0",
    .open = pwm_device_open,
    .close = pwm_device_close,
    .read = NULL,
    .write = NULL,
    .control = pwm_device_control
};

plugin_ops_t *pwm_plugin_init(void) {
    return &pwm_plugin_ops;
}

void pwm_plugin_deinit(void) {
    /* Nothing to release. */
}

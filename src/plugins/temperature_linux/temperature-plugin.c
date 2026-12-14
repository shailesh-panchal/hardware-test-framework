#include "temperature-plugin.h"

#include "temperature-device.h"

static plugin_ops_t temperature_plugin_ops = {
    .name = "temperature_linux",
    .version = "1.0.0",
    .open = temperature_device_open,
    .close = temperature_device_close,
    .read = NULL,
    .write = NULL,
    .control = temperature_device_control
};

plugin_ops_t *temperature_plugin_init(void) {
    return &temperature_plugin_ops;
}

void temperature_plugin_deinit(void) {
    /* Nothing to release. */
}

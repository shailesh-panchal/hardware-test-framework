#include "gyroscope-iio-plugin.h"
#include "gyroscope-iio-device.h"

static plugin_ops_t gyroscope_iio_plugin_ops = {
    .name = "gyroscope_iio",
    .version = "1.0.0",
    .open = gyroscope_iio_device_open,
    .close = gyroscope_iio_device_close,
    .read = NULL,
    .write = NULL,
    .control = gyroscope_iio_device_control
};

plugin_ops_t *gyroscope_iio_plugin_init(void) {
    return &gyroscope_iio_plugin_ops;
}

void gyroscope_iio_plugin_deinit(void) {
}

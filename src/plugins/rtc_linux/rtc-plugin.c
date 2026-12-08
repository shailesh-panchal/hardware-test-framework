#include "rtc-plugin.h"
#include "rtc-device.h"

static plugin_ops_t rtc_plugin_ops = {
    .name = "rtc_linux",
    .version = "1.0.0",
    .open = rtc_device_open,
    .close = rtc_device_close,
    .read = rtc_device_read,
    .write = rtc_device_write,
    .control = rtc_device_control
};

plugin_ops_t *rtc_plugin_init(void) {
    return &rtc_plugin_ops;
}

void rtc_plugin_deinit(void) {
}

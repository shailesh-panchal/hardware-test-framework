#include <stdlib.h>

#include "rtc-hal.h"

#define RTC_COMMAND_SET_CONFIGURATION 0U
#define RTC_COMMAND_SET_TIME          1U
#define RTC_COMMAND_GET_TIME          2U

struct rtc_handle {
    plugin_t *plugin;
    void *device_private_data;
};

rtc_handle_t *rtc_hal_open(plugin_t *plugin) {
    rtc_handle_t *handle;

    if ((plugin == NULL) || (plugin->ops == NULL) || (plugin->ops->open == NULL)) {
        return NULL;
    }

    handle = calloc(1, sizeof(*handle));
    if (handle == NULL) {
        return NULL;
    }

    handle->plugin = plugin;
    if (plugin->ops->open(plugin->private_data, &handle->device_private_data) != 0) {
        free(handle);
        return NULL;
    }

    return handle;
}

int32_t rtc_hal_close(rtc_handle_t *handle) {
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

int32_t rtc_hal_configure(rtc_handle_t *handle, const rtc_configuration_t *configuration) {
    if ((handle == NULL) || (configuration == NULL) ||
        (handle->plugin == NULL) || (handle->plugin->ops == NULL) ||
        (handle->plugin->ops->control == NULL)) {
        return -1;
    }

    return handle->plugin->ops->control(handle->device_private_data,
                                        RTC_COMMAND_SET_CONFIGURATION,
                                        (void *)configuration);
}

int32_t rtc_hal_set_time(rtc_handle_t *handle, const struct rtc_time_value *time_value) {
    if ((handle == NULL) || (time_value == NULL) ||
        (handle->plugin == NULL) || (handle->plugin->ops == NULL) ||
        (handle->plugin->ops->control == NULL)) {
        return -1;
    }

    return handle->plugin->ops->control(handle->device_private_data,
                                        RTC_COMMAND_SET_TIME,
                                        (void *)time_value);
}

int32_t rtc_hal_get_time(rtc_handle_t *handle, struct rtc_time_value *time_value) {
    if ((handle == NULL) || (time_value == NULL) ||
        (handle->plugin == NULL) || (handle->plugin->ops == NULL) ||
        (handle->plugin->ops->control == NULL)) {
        return -1;
    }

    return handle->plugin->ops->control(handle->device_private_data,
                                        RTC_COMMAND_GET_TIME,
                                        time_value);
}

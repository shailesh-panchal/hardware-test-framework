#include <stdlib.h>

#include "gyroscope-hal.h"

#define GYROSCOPE_COMMAND_SET_CONFIGURATION 0U
#define GYROSCOPE_COMMAND_READ_SAMPLE       1U

struct gyroscope_handle {
    plugin_t *plugin;
    void *device_private_data;
};

gyroscope_handle_t *gyroscope_hal_open(plugin_t *plugin) {
    gyroscope_handle_t *handle;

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

int32_t gyroscope_hal_close(gyroscope_handle_t *handle) {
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

int32_t gyroscope_hal_configure(gyroscope_handle_t *handle,
                                const gyroscope_configuration_t *configuration) {
    if ((handle == NULL) || (configuration == NULL) ||
        (handle->plugin == NULL) || (handle->plugin->ops == NULL) ||
        (handle->plugin->ops->control == NULL)) {
        return -1;
    }

    return handle->plugin->ops->control(handle->device_private_data,
                                        GYROSCOPE_COMMAND_SET_CONFIGURATION,
                                        (void *)configuration);
}

int32_t gyroscope_hal_read(gyroscope_handle_t *handle, gyroscope_axes_t *axes) {
    if ((handle == NULL) || (axes == NULL) ||
        (handle->plugin == NULL) || (handle->plugin->ops == NULL) ||
        (handle->plugin->ops->control == NULL)) {
        return -1;
    }

    return handle->plugin->ops->control(handle->device_private_data,
                                        GYROSCOPE_COMMAND_READ_SAMPLE,
                                        axes);
}

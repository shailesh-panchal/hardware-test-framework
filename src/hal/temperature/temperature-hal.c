#include <stdlib.h>

#include "temperature-hal.h"

struct temperature_handle {
    plugin_t *plugin;
    void *device_private_data;
};

static int32_t temperature_hal_control(temperature_handle_t *handle,
                                       temperature_command_t command,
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

temperature_handle_t *temperature_hal_open(plugin_t *plugin) {
    temperature_handle_t *handle;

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

int32_t temperature_hal_close(temperature_handle_t *handle) {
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

int32_t temperature_hal_configure(temperature_handle_t *handle,
                                  const temperature_configuration_t *configuration) {
    if (configuration == NULL) {
        return -1;
    }

    return temperature_hal_control(handle,
                                   TEMPERATURE_COMMAND_SET_CONFIGURATION,
                                   (void *)configuration);
}

int32_t temperature_hal_read(temperature_handle_t *handle,
                             temperature_reading_t *reading) {
    if (reading == NULL) {
        return -1;
    }

    return temperature_hal_control(handle, TEMPERATURE_COMMAND_READ, reading);
}

#include <stdlib.h>

#include "i2c-hal.h"

struct i2c_handle {
    plugin_t *plugin;
    void *device_private_data;
};

i2c_handle_t *i2c_hal_open(plugin_t *plugin) {
    i2c_handle_t *handle;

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

int32_t i2c_hal_close(i2c_handle_t *handle) {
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

int32_t i2c_hal_configure(i2c_handle_t *handle,
                          const i2c_configuration_t *configuration) {
    if ((handle == NULL) || (configuration == NULL) ||
        (handle->plugin == NULL) || (handle->plugin->ops == NULL) ||
        (handle->plugin->ops->control == NULL)) {
        return -1;
    }

    return handle->plugin->ops->control(handle->device_private_data,
                                        I2C_COMMAND_SET_CONFIGURATION,
                                        (void *)configuration);
}

int32_t i2c_hal_read(i2c_handle_t *handle, void *buffer, uint32_t size) {
    if ((handle == NULL) || (buffer == NULL) || (size == 0U) ||
        (handle->plugin == NULL) || (handle->plugin->ops == NULL) ||
        (handle->plugin->ops->read == NULL)) {
        return -1;
    }

    return handle->plugin->ops->read(handle->device_private_data, buffer, size);
}

int32_t i2c_hal_write(i2c_handle_t *handle, const void *buffer, uint32_t size) {
    if ((handle == NULL) || (buffer == NULL) || (size == 0U) ||
        (handle->plugin == NULL) || (handle->plugin->ops == NULL) ||
        (handle->plugin->ops->write == NULL)) {
        return -1;
    }

    return handle->plugin->ops->write(handle->device_private_data, buffer, size);
}

int32_t i2c_hal_write_read(i2c_handle_t *handle,
                           const uint8_t *tx_buffer,
                           uint32_t tx_size,
                           uint8_t *rx_buffer,
                           uint32_t rx_size) {
    i2c_transfer_t transfer;

    if ((handle == NULL) || (tx_buffer == NULL) || (tx_size == 0U) ||
        (rx_buffer == NULL) || (rx_size == 0U) ||
        (handle->plugin == NULL) || (handle->plugin->ops == NULL)) {
        return -1;
    }

    if (handle->plugin->ops->control != NULL) {
        transfer.tx_buffer = tx_buffer;
        transfer.tx_size = tx_size;
        transfer.rx_buffer = rx_buffer;
        transfer.rx_size = rx_size;

        if (handle->plugin->ops->control(handle->device_private_data,
                                         I2C_COMMAND_WRITE_READ,
                                         &transfer) == 0) {
            return 0;
        }
    }

    if ((i2c_hal_write(handle, tx_buffer, tx_size) != (int32_t)tx_size) ||
        (i2c_hal_read(handle, rx_buffer, rx_size) != (int32_t)rx_size)) {
        return -1;
    }

    return 0;
}

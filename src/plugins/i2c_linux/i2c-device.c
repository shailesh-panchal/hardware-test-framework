#include "i2c-device.h"

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>

static int32_t i2c_open_bus(const char *bus, uint16_t address, int *fd_out) {
    int fd = open(bus, O_RDWR);
    if (fd < 0) {
        return -1;
    }

    if (ioctl(fd, I2C_SLAVE, address) < 0) {
        close(fd);
        return -1;
    }

    *fd_out = fd;
    return 0;
}

int32_t i2c_device_open(void *plugin_private_data, void **device_private_data) {
    i2c_device_context_t *context;

    (void)plugin_private_data;

    if (device_private_data == NULL) {
        return -1;
    }

    context = (i2c_device_context_t *)calloc(1, sizeof(i2c_device_context_t));
    if (context == NULL) {
        return -1;
    }

    context->fd = -1;
    *device_private_data = context;
    return 0;
}

int32_t i2c_device_close(void *device_private_data) {
    i2c_device_context_t *context = (i2c_device_context_t *)device_private_data;

    if (context == NULL) {
        return -1;
    }

    if (context->fd >= 0) {
        close(context->fd);
        context->fd = -1;
    }

    free(context);
    return 0;
}

int32_t i2c_device_read(void *device_private_data, void *buffer, uint32_t size) {
    i2c_device_context_t *context = (i2c_device_context_t *)device_private_data;

    if ((context == NULL) || (buffer == NULL) || (size == 0)) {
        return -1;
    }

    if (context->fd < 0) {
        return -1;
    }

    ssize_t bytes_read = read(context->fd, buffer, size);
    if (bytes_read < 0) {
        return -1;
    }

    return (int32_t)bytes_read;
}

int32_t i2c_device_write(void *device_private_data, const void *buffer, uint32_t size) {
    i2c_device_context_t *context = (i2c_device_context_t *)device_private_data;

    if ((context == NULL) || (buffer == NULL) || (size == 0)) {
        return -1;
    }

    if (context->fd < 0) {
        return -1;
    }

    ssize_t bytes_written = write(context->fd, buffer, size);
    if (bytes_written < 0) {
        return -1;
    }

    return (int32_t)bytes_written;
}

int32_t i2c_device_control(void *device_private_data, uint32_t command, void *argument) {
    i2c_device_context_t *context = (i2c_device_context_t *)device_private_data;
    i2c_configuration_t *configuration;

    if ((context == NULL) || (argument == NULL)) {
        return -1;
    }

    switch (command) {
    case I2C_COMMAND_SET_CONFIGURATION:
        configuration = (i2c_configuration_t *)argument;
        if (configuration->bus[0] == '\0') {
            return -1;
        }

        if (context->fd >= 0) {
            close(context->fd);
            context->fd = -1;
        }

        if (i2c_open_bus(configuration->bus, configuration->address, &context->fd) != 0) {
            return -1;
        }

        memcpy(&context->configuration, configuration, sizeof(i2c_configuration_t));
        return 0;

    case I2C_COMMAND_WRITE_READ: {
        i2c_transfer_t *transfer = (i2c_transfer_t *)argument;
        struct i2c_msg messages[2];
        struct i2c_rdwr_ioctl_data ioctl_data;

        if ((context->fd < 0) || (transfer == NULL) ||
            (transfer->tx_buffer == NULL) || (transfer->tx_size == 0U) ||
            (transfer->rx_buffer == NULL) || (transfer->rx_size == 0U)) {
            errno = EINVAL;
            return -1;
        }

        messages[0].addr = context->configuration.address;
        messages[0].flags = 0;
        messages[0].len = (uint16_t)transfer->tx_size;
        messages[0].buf = (uint8_t *)transfer->tx_buffer;

        messages[1].addr = context->configuration.address;
        messages[1].flags = I2C_M_RD;
        messages[1].len = (uint16_t)transfer->rx_size;
        messages[1].buf = transfer->rx_buffer;

        ioctl_data.msgs = messages;
        ioctl_data.nmsgs = 2U;

        if (ioctl(context->fd, I2C_RDWR, &ioctl_data) >= 0) {
            return 0;
        }

        if (errno == ENOTTY) {
            if ((write(context->fd, transfer->tx_buffer, transfer->tx_size) ==
                 (ssize_t)transfer->tx_size) &&
                (read(context->fd, transfer->rx_buffer, transfer->rx_size) ==
                 (ssize_t)transfer->rx_size)) {
                return 0;
            }
        }
        return -1;
    }

    default:
        return -1;
    }
}

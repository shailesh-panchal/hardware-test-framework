#ifndef I2C_HAL_H
#define I2C_HAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "plugin.h"

#define I2C_BUS_PATH_LENGTH 64

/**
 * @brief I2C control commands dispatched through plugin_ops_t::control.
 */
typedef enum {
    I2C_COMMAND_SET_CONFIGURATION = 0,
    I2C_COMMAND_WRITE_READ
} i2c_command_t;

/**
 * @brief I2C device configuration parameters.
 */
typedef struct {
    char bus[I2C_BUS_PATH_LENGTH];
    uint16_t address;
    uint32_t frequency_hz;
} i2c_configuration_t;

/**
 * @brief Combined write-then-read I2C transfer descriptor.
 */
typedef struct {
    const uint8_t *tx_buffer;
    uint32_t tx_size;
    uint8_t *rx_buffer;
    uint32_t rx_size;
} i2c_transfer_t;

typedef struct i2c_handle i2c_handle_t;

i2c_handle_t *i2c_hal_open(plugin_t *plugin);
int32_t i2c_hal_close(i2c_handle_t *handle);
int32_t i2c_hal_configure(i2c_handle_t *handle,
                          const i2c_configuration_t *configuration);
int32_t i2c_hal_read(i2c_handle_t *handle, void *buffer, uint32_t size);
int32_t i2c_hal_write(i2c_handle_t *handle, const void *buffer, uint32_t size);
int32_t i2c_hal_write_read(i2c_handle_t *handle,
                           const uint8_t *tx_buffer,
                           uint32_t tx_size,
                           uint8_t *rx_buffer,
                           uint32_t rx_size);

#ifdef __cplusplus
}
#endif

#endif /* I2C_HAL_H */

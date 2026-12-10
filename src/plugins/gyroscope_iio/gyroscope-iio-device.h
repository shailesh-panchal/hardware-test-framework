#ifndef GYROSCOPE_IIO_DEVICE_H
#define GYROSCOPE_IIO_DEVICE_H

#include <stdint.h>

int32_t gyroscope_iio_device_open(void *plugin_private_data,
                                   void **device_private_data);
int32_t gyroscope_iio_device_close(void *device_private_data);
int32_t gyroscope_iio_device_control(void *device_private_data,
                                      uint32_t command,
                                      void *argument);

#endif /* GYROSCOPE_IIO_DEVICE_H */

#ifndef TEMPERATURE_DEVICE_H
#define TEMPERATURE_DEVICE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

int32_t temperature_device_open(void *plugin_private_data,
                                void **device_private_data);
int32_t temperature_device_close(void *device_private_data);
int32_t temperature_device_control(void *device_private_data,
                                   uint32_t command,
                                   void *argument);

#ifdef __cplusplus
}
#endif

#endif /* TEMPERATURE_DEVICE_H */

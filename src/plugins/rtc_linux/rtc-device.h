#ifndef RTC_DEVICE_H
#define RTC_DEVICE_H

#include <stdint.h>
#include "rtc-hal.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char device[64];
} rtc_device_configuration_t;

int32_t rtc_device_open(void *plugin_private_data, void **device_private_data);
int32_t rtc_device_close(void *device_private_data);
int32_t rtc_device_read(void *device_private_data, void *buffer, uint32_t size);
int32_t rtc_device_write(void *device_private_data, const void *buffer, uint32_t size);
int32_t rtc_device_control(void *device_private_data, uint32_t command, void *argument);

#ifdef __cplusplus
}
#endif

#endif /* RTC_DEVICE_H */

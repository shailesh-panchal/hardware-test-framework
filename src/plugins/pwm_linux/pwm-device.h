#ifndef PWM_DEVICE_H
#define PWM_DEVICE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

int32_t pwm_device_open(void *plugin_private_data, void **device_private_data);
int32_t pwm_device_close(void *device_private_data);
int32_t pwm_device_control(void *device_private_data,
                           uint32_t command,
                           void *argument);

#ifdef __cplusplus
}
#endif

#endif /* PWM_DEVICE_H */

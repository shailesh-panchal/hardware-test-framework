#ifndef RTC_HAL_H
#define RTC_HAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <time.h>
#include "plugin.h"

typedef struct {
    char device[64];
} rtc_configuration_t;

struct rtc_time_value {
    uint32_t tm_sec;
    uint32_t tm_min;
    uint32_t tm_hour;
    uint32_t tm_mday;
    uint32_t tm_mon;
    uint32_t tm_year;
};

typedef struct rtc_handle rtc_handle_t;

rtc_handle_t *rtc_hal_open(plugin_t *plugin);
int32_t rtc_hal_close(rtc_handle_t *handle);
int32_t rtc_hal_configure(rtc_handle_t *handle, const rtc_configuration_t *configuration);
int32_t rtc_hal_set_time(rtc_handle_t *handle, const struct rtc_time_value *time_value);
int32_t rtc_hal_get_time(rtc_handle_t *handle, struct rtc_time_value *time_value);

#ifdef __cplusplus
}
#endif

#endif /* RTC_HAL_H */

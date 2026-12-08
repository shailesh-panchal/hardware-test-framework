#ifndef RTC_PLUGIN_H
#define RTC_PLUGIN_H

#include "plugin.h"

#ifdef __cplusplus
extern "C" {
#endif

plugin_ops_t *rtc_plugin_init(void);
void rtc_plugin_deinit(void);

#ifdef __cplusplus
}
#endif

#endif /* RTC_PLUGIN_H */

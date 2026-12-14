#ifndef PWM_PLUGIN_H
#define PWM_PLUGIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "plugin.h"

/**
 * @brief Plugin entry point called by Plugin Manager after loading pwm_linux.so.
 */
plugin_ops_t *pwm_plugin_init(void);

/**
 * @brief Plugin exit point called by Plugin Manager before unloading pwm_linux.so.
 */
void pwm_plugin_deinit(void);

#ifdef __cplusplus
}
#endif

#endif /* PWM_PLUGIN_H */

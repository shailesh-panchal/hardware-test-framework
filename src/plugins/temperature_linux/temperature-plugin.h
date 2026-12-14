#ifndef TEMPERATURE_PLUGIN_H
#define TEMPERATURE_PLUGIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "plugin.h"

/**
 * @brief Plugin entry point called by Plugin Manager after loading temperature_linux.so.
 */
plugin_ops_t *temperature_plugin_init(void);

/**
 * @brief Plugin exit point called by Plugin Manager before unloading temperature_linux.so.
 */
void temperature_plugin_deinit(void);

#ifdef __cplusplus
}
#endif

#endif /* TEMPERATURE_PLUGIN_H */

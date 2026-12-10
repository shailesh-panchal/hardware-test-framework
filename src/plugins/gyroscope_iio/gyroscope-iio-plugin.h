#ifndef GYROSCOPE_IIO_PLUGIN_H
#define GYROSCOPE_IIO_PLUGIN_H

#include "plugin.h"

plugin_ops_t *gyroscope_iio_plugin_init(void);
void gyroscope_iio_plugin_deinit(void);

#endif /* GYROSCOPE_IIO_PLUGIN_H */

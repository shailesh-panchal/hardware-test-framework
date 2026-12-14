#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

#include "temperature-monitoring-test.h"
#include "logger.h"
#include "test-operation.h"
#include "validation-export.h"
#include "validation-runtime.h"

#define TEMP_DEFAULT_SAMPLES            5U
#define TEMP_DEFAULT_SAMPLE_INTERVAL_MS 50U
#define TEMP_DEFAULT_MIN_C              (-40.0)
#define TEMP_DEFAULT_MAX_C              85.0
#define TEMP_DEFAULT_MAX_SPREAD_C       5.0

static int32_t temperature_monitoring_setup(void *context);
static int32_t temperature_monitoring_execute(void *context);
static int32_t temperature_monitoring_cleanup(void *context);

typedef struct {
    temperature_handle_t *temperature;
    temperature_configuration_t configuration;
} temperature_monitoring_context_t;

static temperature_monitoring_context_t temperature_monitoring_context = {
    .temperature = NULL
};

static test_operations_t temperature_monitoring_ops = {
    .setup = temperature_monitoring_setup,
    .execute = temperature_monitoring_execute,
    .cleanup = temperature_monitoring_cleanup
};

static const validation_descriptor_t temperature_monitoring_descriptor = {
    .name = "temperature_monitoring_test",
    .context = &temperature_monitoring_context,
    .ops = &temperature_monitoring_ops
};

static int32_t temperature_monitoring_setup(void *context) {
    temperature_monitoring_context_t *ctx = context;

    if (ctx == NULL) {
        return -1;
    }

    ctx->configuration = (temperature_configuration_t){0};
    ctx->temperature = validation_runtime_open_temperature("ambient_temperature",
                                                           &ctx->configuration);
    if (ctx->temperature == NULL) {
        LOG_ERROR("Temperature test FAILED: unable to open/configure 'ambient_temperature'.");
        return -1;
    }

    LOG_INFO("Temperature test setup PASS: device opened and configured.");
    return 0;
}

static int32_t temperature_monitoring_execute(void *context) {
    temperature_monitoring_context_t *ctx = context;
    uint32_t samples;
    uint32_t interval_ms;
    double min_limit;
    double max_limit;
    double max_spread;
    double sum_c = 0.0;
    double observed_min = 0.0;
    double observed_max = 0.0;

    if ((ctx == NULL) || (ctx->temperature == NULL)) {
        LOG_ERROR("Temperature test FAILED: temperature handle is NULL.");
        return -1;
    }

    samples = (ctx->configuration.samples > 0U)
                  ? ctx->configuration.samples
                  : TEMP_DEFAULT_SAMPLES;
    interval_ms = (ctx->configuration.sample_interval_ms > 0U)
                      ? ctx->configuration.sample_interval_ms
                      : TEMP_DEFAULT_SAMPLE_INTERVAL_MS;

    if ((ctx->configuration.min_temp_c == 0.0) &&
        (ctx->configuration.max_temp_c == 0.0)) {
        min_limit = TEMP_DEFAULT_MIN_C;
        max_limit = TEMP_DEFAULT_MAX_C;
    } else {
        min_limit = ctx->configuration.min_temp_c;
        max_limit = ctx->configuration.max_temp_c;
    }

    if (min_limit >= max_limit) {
        LOG_ERROR("Temperature test FAILED: invalid temperature bounds [%.2f, %.2f].",
                  min_limit, max_limit);
        return -1;
    }

    max_spread = (ctx->configuration.max_spread_c > 0.0)
                     ? ctx->configuration.max_spread_c
                     : TEMP_DEFAULT_MAX_SPREAD_C;

    for (uint32_t index = 0U; index < samples; index++) {
        temperature_reading_t reading = {0};

        if (temperature_hal_read(ctx->temperature, &reading) != 0) {
            LOG_ERROR("Temperature test FAILED: sysfs read failed at sample %u/%u.",
                      index + 1U, samples);
            return -1;
        }

        if ((reading.celsius < min_limit) || (reading.celsius > max_limit)) {
            LOG_ERROR("Temperature test FAILED: sample %u (%.3f C from %s) outside [%.2f, %.2f] C.",
                      index + 1U, reading.celsius, reading.source_path,
                      min_limit, max_limit);
            return -1;
        }

        if (index == 0U) {
            observed_min = reading.celsius;
            observed_max = reading.celsius;
        } else {
            if (reading.celsius < observed_min) {
                observed_min = reading.celsius;
            }
            if (reading.celsius > observed_max) {
                observed_max = reading.celsius;
            }
        }

        sum_c += reading.celsius;
        LOG_INFO("Ambient temperature sample %u/%u [%s]: %.3f C (%s)",
                 index + 1U, samples,
                 reading.label[0] != '\0' ? reading.label : "sensor",
                 reading.celsius, reading.source_path);

        if ((index + 1U) < samples) {
            usleep(interval_ms * 1000U);
        }
    }

    if ((observed_max - observed_min) > max_spread) {
        LOG_ERROR("Temperature test FAILED: spread %.3f C exceeded max_spread_c %.2f C.",
                  observed_max - observed_min, max_spread);
        return -1;
    }

    LOG_INFO("Temperature test PASS: mean ambient temperature = %.3f C (spread = %.3f C).",
             sum_c / (double)samples, observed_max - observed_min);
    return 0;
}

static int32_t temperature_monitoring_cleanup(void *context) {
    temperature_monitoring_context_t *ctx = context;

    if (ctx == NULL) {
        return -1;
    }

    if (ctx->temperature != NULL) {
        validation_runtime_close_temperature(ctx->temperature);
        ctx->temperature = NULL;
    }

    return 0;
}

int32_t temperature_monitoring_test_register(validation_system_t *system) {
    if (system == NULL) {
        return -1;
    }

    return validation_system_register(system,
                                      temperature_monitoring_descriptor.name);
}

VALIDATION_EXPORT(temperature_monitoring)

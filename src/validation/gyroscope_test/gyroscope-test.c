#include <float.h>
#include <stdlib.h>
#include <unistd.h>

#include "gyroscope-test.h"
#include "logger.h"
#include "test-operation.h"
#include "validation-export.h"
#include "validation-runtime.h"

static int32_t gyroscope_setup(void *context);
static int32_t gyroscope_execute(void *context);
static int32_t gyroscope_cleanup(void *context);

typedef struct {
    gyroscope_handle_t *gyroscope;
    gyroscope_configuration_t configuration;
} gyroscope_test_context_t;

static gyroscope_test_context_t gyroscope_test_context;

static test_operations_t gyroscope_test_ops = {
    .setup = gyroscope_setup,
    .execute = gyroscope_execute,
    .cleanup = gyroscope_cleanup
};

static const validation_descriptor_t gyroscope_test_descriptor = {
    .name = "gyroscope_test",
    .context = &gyroscope_test_context,
    .ops = &gyroscope_test_ops
};

static int32_t gyroscope_setup(void *context) {
    gyroscope_test_context_t *ctx = context;

    if (ctx == NULL) {
        return -1;
    }

    ctx->gyroscope = validation_runtime_open_gyroscope("primary_gyroscope",
                                                       &ctx->configuration);
    if (ctx->gyroscope == NULL) {
        LOG_ERROR("Gyroscope test FAILED: device is unavailable or identity/configuration check failed.");
        return -1;
    }

    LOG_INFO("Gyroscope setup PASS: device opened and configured.");
    return 0;
}

static int32_t gyroscope_execute(void *context) {
    gyroscope_test_context_t *ctx = context;
    gyroscope_axes_t average = {0.0, 0.0, 0.0};
    gyroscope_axes_t mean_square = {0.0, 0.0, 0.0};
    uint32_t samples;

    if ((ctx == NULL) || (ctx->gyroscope == NULL)) {
        LOG_ERROR("Gyroscope test FAILED: device handle is NULL.");
        return -1;
    }

    if (ctx->configuration.stationary_samples == 0U) {
        ctx->configuration.stationary_samples = 50U;
    }
    if (ctx->configuration.sample_interval_ms == 0U) {
        ctx->configuration.sample_interval_ms = 20U;
    }
    if (ctx->configuration.max_noise_dps <= 0.0) {
        ctx->configuration.max_noise_dps = 2.0;
    }
    if (ctx->configuration.max_absolute_dps <= 0.0) {
        ctx->configuration.max_absolute_dps = 250.0;
    }

    samples = ctx->configuration.stationary_samples;

    for (uint32_t index = 0; index < samples; index++) {
        gyroscope_axes_t axes = {0.0, 0.0, 0.0};

        if (gyroscope_hal_read(ctx->gyroscope, &axes) != 0) {
            LOG_ERROR("Gyroscope test FAILED: unable to read sample %u.", index + 1U);
            return -1;
        }

        if (axes.x > ctx->configuration.max_absolute_dps ||
            axes.x < -ctx->configuration.max_absolute_dps ||
            axes.y > ctx->configuration.max_absolute_dps ||
            axes.y < -ctx->configuration.max_absolute_dps ||
            axes.z > ctx->configuration.max_absolute_dps ||
            axes.z < -ctx->configuration.max_absolute_dps) {
            LOG_ERROR("Gyroscope test FAILED: sample %u is outside ±%.2f deg/s.",
                      index + 1U, ctx->configuration.max_absolute_dps);
            return -1;
        }

        average.x += axes.x;
        average.y += axes.y;
        average.z += axes.z;
        usleep(ctx->configuration.sample_interval_ms * 1000U);
    }

    average.x /= (double)samples;
    average.y /= (double)samples;
    average.z /= (double)samples;

    for (uint32_t index = 0; index < samples; index++) {
        gyroscope_axes_t axes = {0.0, 0.0, 0.0};
        double dx;
        double dy;
        double dz;

        if (gyroscope_hal_read(ctx->gyroscope, &axes) != 0) {
            LOG_ERROR("Gyroscope test FAILED: unable to calculate sample noise.");
            return -1;
        }

        dx = axes.x - average.x;
        dy = axes.y - average.y;
        dz = axes.z - average.z;
        mean_square.x += dx * dx;
        mean_square.y += dy * dy;
        mean_square.z += dz * dz;
        usleep(ctx->configuration.sample_interval_ms * 1000U);
    }

    mean_square.x /= (double)samples;
    mean_square.y /= (double)samples;
    mean_square.z /= (double)samples;

    {
        double threshold = ctx->configuration.max_noise_dps;
        double threshold_squared = threshold * threshold;

        if (mean_square.x > threshold_squared ||
            mean_square.y > threshold_squared ||
            mean_square.z > threshold_squared) {
            LOG_ERROR("Gyroscope test FAILED: stationary noise exceeded %.2f deg/s RMS.", threshold);
            return -1;
        }
    }

    LOG_INFO("Gyroscope test PASS: stationary X/Y/Z samples are readable and stable.");
    return 0;
}

static int32_t gyroscope_cleanup(void *context) {
    gyroscope_test_context_t *ctx = context;

    if (ctx == NULL) {
        return -1;
    }

    if (ctx->gyroscope != NULL) {
        gyroscope_hal_close(ctx->gyroscope);
        ctx->gyroscope = NULL;
    }

    return 0;
}

int32_t gyroscope_test_register(validation_system_t *system) {
    if (system == NULL) {
        return -1;
    }

    return validation_system_register(system, gyroscope_test_descriptor.name);
}

VALIDATION_EXPORT(gyroscope_test)

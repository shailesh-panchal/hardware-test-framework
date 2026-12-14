#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

#include "pwm-led-test.h"
#include "logger.h"
#include "test-operation.h"
#include "validation-export.h"
#include "validation-runtime.h"

#define PWM_LED_DEFAULT_STEP_DELAY_MS 200U

static int32_t pwm_led_setup(void *context);
static int32_t pwm_led_execute(void *context);
static int32_t pwm_led_cleanup(void *context);

typedef struct {
    pwm_handle_t *pwm;
    pwm_configuration_t configuration;
} pwm_led_context_t;

static pwm_led_context_t pwm_led_context = {
    .pwm = NULL
};

static test_operations_t pwm_led_ops = {
    .setup = pwm_led_setup,
    .execute = pwm_led_execute,
    .cleanup = pwm_led_cleanup
};

static const validation_descriptor_t pwm_led_descriptor = {
    .name = "pwm_led_test",
    .context = &pwm_led_context,
    .ops = &pwm_led_ops
};

static uint32_t pwm_led_abs_diff(uint32_t a, uint32_t b) {
    return (a >= b) ? (a - b) : (b - a);
}

static int32_t pwm_led_setup(void *context) {
    pwm_led_context_t *ctx = context;

    if (ctx == NULL) {
        return -1;
    }

    ctx->configuration = (pwm_configuration_t){0};
    ctx->pwm = validation_runtime_open_pwm("pwm_status_led", &ctx->configuration);
    if (ctx->pwm == NULL) {
        LOG_ERROR("PWM LED test FAILED: unable to open/configure 'pwm_status_led'.");
        return -1;
    }

    LOG_INFO("PWM LED setup PASS: device opened and configured.");
    return 0;
}

static int32_t pwm_led_execute(void *context) {
    pwm_led_context_t *ctx = context;
    const uint32_t sweep_steps[] = { 0U, 25U, 50U, 75U, 100U, 50U, 0U };
    const uint32_t step_count = (uint32_t)(sizeof(sweep_steps) / sizeof(sweep_steps[0]));
    uint32_t step_delay_ms;
    pwm_state_t state = {0};

    if ((ctx == NULL) || (ctx->pwm == NULL)) {
        LOG_ERROR("PWM LED test FAILED: handle is NULL.");
        return -1;
    }

    step_delay_ms = (ctx->configuration.step_delay_ms > 0U)
                        ? ctx->configuration.step_delay_ms
                        : PWM_LED_DEFAULT_STEP_DELAY_MS;

    if (pwm_hal_enable(ctx->pwm, true) != 0) {
        LOG_ERROR("PWM LED test FAILED: unable to enable PWM output.");
        return -1;
    }

    if ((pwm_hal_get_state(ctx->pwm, &state) != 0) || !state.enabled) {
        LOG_ERROR("PWM LED test FAILED: device did not report enabled state.");
        return -1;
    }

    for (uint32_t index = 0U; index < step_count; index++) {
        uint32_t target_percent = sweep_steps[index];
        uint32_t tolerance_percent = 1U;

        if (pwm_hal_set_duty_percent(ctx->pwm, target_percent) != 0) {
            LOG_ERROR("PWM LED test FAILED: unable to set duty to %u%%.",
                      target_percent);
            return -1;
        }

        if (pwm_hal_get_state(ctx->pwm, &state) != 0) {
            LOG_ERROR("PWM LED test FAILED: unable to read back state at %u%%.",
                      target_percent);
            return -1;
        }

        if ((state.backend == PWM_BACKEND_LED_CLASS) &&
            (state.max_brightness > 0U)) {
            tolerance_percent = (100U / (2U * state.max_brightness)) + 1U;
        }

        if (pwm_led_abs_diff(state.duty_percent, target_percent) > tolerance_percent) {
            LOG_ERROR("PWM LED test FAILED: expected ~%u%% duty, read back %u%%.",
                      target_percent, state.duty_percent);
            return -1;
        }

        LOG_INFO("PWM LED step %u/%u: target=%u%%, readback=%u%%",
                 index + 1U, step_count, target_percent, state.duty_percent);

        usleep(step_delay_ms * 1000U);
    }

    if (pwm_hal_enable(ctx->pwm, false) != 0) {
        LOG_ERROR("PWM LED test FAILED: unable to disable PWM output.");
        return -1;
    }

    if ((pwm_hal_get_state(ctx->pwm, &state) != 0) || state.enabled) {
        LOG_ERROR("PWM LED test FAILED: device did not report disabled state.");
        return -1;
    }

    LOG_INFO("PWM LED validation PASS.");
    return 0;
}

static int32_t pwm_led_cleanup(void *context) {
    pwm_led_context_t *ctx = context;

    if (ctx == NULL) {
        return -1;
    }

    if (ctx->pwm != NULL) {
        (void)pwm_hal_set_duty_percent(ctx->pwm, 0U);
        (void)pwm_hal_enable(ctx->pwm, false);
        validation_runtime_close_pwm(ctx->pwm);
        ctx->pwm = NULL;
    }

    return 0;
}

int32_t pwm_led_test_register(validation_system_t *system) {
    if (system == NULL) {
        return -1;
    }

    return validation_system_register(system, pwm_led_descriptor.name);
}

VALIDATION_EXPORT(pwm_led)

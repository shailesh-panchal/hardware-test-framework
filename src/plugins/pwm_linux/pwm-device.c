#include "pwm-device.h"

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "pwm-hal.h"
#include "safe_string.h"

#define PWM_SYSFS_BASE          "/sys/class/pwm"
#define PWM_LED_SYSFS_BASE      "/sys/class/leds"
#define PWM_DEFAULT_PERIOD_NS   1000000U
#define PWM_EXPORT_RETRY_COUNT  10U
#define PWM_EXPORT_RETRY_US     5000U
#define PWM_DEVICE_PATH_SIZE    512U
#define PWM_ATTR_PATH_SIZE      576U
#define PWM_TRIGGER_NAME_SIZE   64U

typedef struct pwm_device_context pwm_device_context_t;

typedef struct {
    int32_t (*configure)(pwm_device_context_t *ctx,
                         const pwm_configuration_t *config);
    int32_t (*set_period)(pwm_device_context_t *ctx, uint32_t period_ns);
    int32_t (*set_duty_cycle)(pwm_device_context_t *ctx, uint32_t duty_cycle_ns);
    int32_t (*set_duty_percent)(pwm_device_context_t *ctx, uint32_t percent);
    int32_t (*set_polarity)(pwm_device_context_t *ctx, pwm_polarity_t polarity);
    int32_t (*set_enable)(pwm_device_context_t *ctx, bool enable);
    int32_t (*get_state)(pwm_device_context_t *ctx, pwm_state_t *state);
    void (*cleanup)(pwm_device_context_t *ctx);
} pwm_backend_ops_t;

struct pwm_device_context {
    pwm_configuration_t configuration;
    pwm_backend_t active_backend;
    const pwm_backend_ops_t *backend_ops;

    /* PWM sysfs state */
    char chip_path[PWM_DEVICE_PATH_SIZE];
    char channel_path[PWM_DEVICE_PATH_SIZE];
    uint32_t period_ns;
    uint32_t duty_cycle_ns;
    bool exported_by_us;

    /* LED class sysfs state */
    char led_path[PWM_DEVICE_PATH_SIZE];
    uint32_t max_brightness;
    uint32_t configured_brightness;
    uint32_t duty_percent;
    char saved_trigger[PWM_TRIGGER_NAME_SIZE];
    bool has_saved_trigger;

    bool enabled;
    bool configured;
};

static int32_t pwm_build_attr_path(char *out,
                                   size_t out_size,
                                   const char *base_path,
                                   const char *attribute) {
    if (!safe_sprintf(out, out_size, "%s/%s", base_path, attribute)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return 0;
}

static bool pwm_dir_exists(const char *path) {
    struct stat st;

    if ((path == NULL) || (stat(path, &st) != 0)) {
        return false;
    }
    return S_ISDIR(st.st_mode);
}

static bool pwm_file_exists(const char *path) {
    struct stat st;

    return (path != NULL) && (stat(path, &st) == 0);
}

static int32_t pwm_write_text(const char *path, const char *text) {
    FILE *file;

    if ((path == NULL) || (text == NULL)) {
        errno = EINVAL;
        return -1;
    }

    file = fopen(path, "w");
    if (file == NULL) {
        return -1;
    }

    if (fputs(text, file) == EOF) {
        int saved_errno = errno;
        fclose(file);
        errno = saved_errno;
        return -1;
    }

    if (fclose(file) != 0) {
        return -1;
    }

    return 0;
}

static int32_t pwm_write_u32(const char *path, uint32_t value) {
    char buffer[32];

    if (!safe_sprintf(buffer, sizeof(buffer), "%u", value)) {
        errno = EINVAL;
        return -1;
    }

    return pwm_write_text(path, buffer);
}

static int32_t pwm_read_text(const char *path, char *buffer, size_t buffer_size) {
    FILE *file;

    if ((path == NULL) || (buffer == NULL) || (buffer_size == 0U)) {
        errno = EINVAL;
        return -1;
    }

    file = fopen(path, "r");
    if (file == NULL) {
        return -1;
    }

    if (fgets(buffer, (int)buffer_size, file) == NULL) {
        int saved_errno = errno;
        fclose(file);
        errno = saved_errno;
        return -1;
    }

    fclose(file);
    buffer[strcspn(buffer, "\r\n")] = '\0';
    return 0;
}

static int32_t pwm_read_u32(const char *path, uint32_t *value) {
    char buffer[64] = {0};
    char *end = NULL;
    unsigned long parsed;

    if (value == NULL) {
        errno = EINVAL;
        return -1;
    }

    if (pwm_read_text(path, buffer, sizeof(buffer)) != 0) {
        return -1;
    }

    errno = 0;
    parsed = strtoul(buffer, &end, 10);
    if ((errno != 0) || (end == buffer)) {
        errno = EINVAL;
        return -1;
    }

    *value = (uint32_t)parsed;
    return 0;
}

static int32_t pwm_resolve_sysfs_base(const char *input,
                                      const char *default_prefix,
                                      char *output,
                                      size_t output_size) {
    if ((input == NULL) || (input[0] == '\0')) {
        errno = EINVAL;
        return -1;
    }

    if (strchr(input, '/') != NULL) {
        if (safe_string_copy(output, input, output_size) >= output_size) {
            errno = ENAMETOOLONG;
            return -1;
        }
        return 0;
    }

    if (!safe_sprintf(output, output_size, "%s/%s", default_prefix, input)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return 0;
}

static uint32_t pwm_percent_to_value(uint32_t scale_max, uint32_t percent) {
    if (percent >= 100U) {
        return scale_max;
    }
    return (uint32_t)(((uint64_t)scale_max * (uint64_t)percent + 50ULL) / 100ULL);
}

static uint32_t pwm_value_to_percent(uint32_t value, uint32_t scale_max) {
    if (scale_max == 0U) {
        return 0U;
    }
    if (value >= scale_max) {
        return 100U;
    }
    return (uint32_t)(((uint64_t)value * 100ULL + ((uint64_t)scale_max / 2ULL)) /
                      (uint64_t)scale_max);
}

/*---------------------------------------------------------------------------
 * Linux PWM Sysfs Backend (/sys/class/pwm/pwmchipN/pwmM)
 *---------------------------------------------------------------------------*/

static int32_t pwm_sysfs_write_attr_u32(const pwm_device_context_t *ctx,
                                        const char *attribute,
                                        uint32_t value) {
    char path[PWM_ATTR_PATH_SIZE] = {0};

    if (pwm_build_attr_path(path, sizeof(path), ctx->channel_path, attribute) != 0) {
        return -1;
    }
    return pwm_write_u32(path, value);
}

static int32_t pwm_sysfs_read_attr_u32(const pwm_device_context_t *ctx,
                                       const char *attribute,
                                       uint32_t *value) {
    char path[PWM_ATTR_PATH_SIZE] = {0};

    if (pwm_build_attr_path(path, sizeof(path), ctx->channel_path, attribute) != 0) {
        return -1;
    }
    return pwm_read_u32(path, value);
}

static int32_t pwm_sysfs_set_duty_cycle(pwm_device_context_t *ctx,
                                        uint32_t duty_cycle_ns) {
    if (duty_cycle_ns > ctx->period_ns) {
        errno = EINVAL;
        return -1;
    }

    if (pwm_sysfs_write_attr_u32(ctx, "duty_cycle", duty_cycle_ns) != 0) {
        return -1;
    }

    ctx->duty_cycle_ns = duty_cycle_ns;
    ctx->duty_percent = pwm_value_to_percent(duty_cycle_ns, ctx->period_ns);
    return 0;
}

static int32_t pwm_sysfs_set_period(pwm_device_context_t *ctx,
                                    uint32_t period_ns) {
    if (period_ns == 0U) {
        errno = EINVAL;
        return -1;
    }

    if (ctx->duty_cycle_ns > period_ns) {
        if (pwm_sysfs_write_attr_u32(ctx, "duty_cycle", period_ns) != 0) {
            return -1;
        }
        ctx->duty_cycle_ns = period_ns;
    }

    if (pwm_sysfs_write_attr_u32(ctx, "period", period_ns) != 0) {
        return -1;
    }

    ctx->period_ns = period_ns;
    ctx->duty_percent = pwm_value_to_percent(ctx->duty_cycle_ns, ctx->period_ns);
    return 0;
}

static int32_t pwm_sysfs_set_duty_percent(pwm_device_context_t *ctx,
                                          uint32_t percent) {
    uint32_t duty_ns;

    if (percent > 100U) {
        errno = EINVAL;
        return -1;
    }

    duty_ns = pwm_percent_to_value(ctx->period_ns, percent);
    if (pwm_sysfs_set_duty_cycle(ctx, duty_ns) != 0) {
        return -1;
    }

    ctx->duty_percent = percent;
    return 0;
}

static int32_t pwm_sysfs_set_polarity(pwm_device_context_t *ctx,
                                      pwm_polarity_t polarity) {
    char path[PWM_ATTR_PATH_SIZE] = {0};
    const char *polarity_text = (polarity == PWM_POLARITY_INVERSED)
                                    ? "inversed"
                                    : "normal";

    if (pwm_build_attr_path(path, sizeof(path), ctx->channel_path, "polarity") != 0) {
        return -1;
    }

    if (!pwm_file_exists(path)) {
        if (polarity == PWM_POLARITY_NORMAL) {
            return 0;
        }
        errno = ENOTSUP;
        return -1;
    }

    return pwm_write_text(path, polarity_text);
}

static int32_t pwm_sysfs_set_enable(pwm_device_context_t *ctx, bool enable) {
    if (pwm_sysfs_write_attr_u32(ctx, "enable", enable ? 1U : 0U) != 0) {
        return -1;
    }

    ctx->enabled = enable;
    return 0;
}

static int32_t pwm_sysfs_get_state(pwm_device_context_t *ctx,
                                   pwm_state_t *state) {
    char path[PWM_ATTR_PATH_SIZE] = {0};
    char polarity_text[32] = {0};
    uint32_t enable_val = 0U;

    memset(state, 0, sizeof(*state));
    state->backend = PWM_BACKEND_SYSFS;

    if ((pwm_sysfs_read_attr_u32(ctx, "period", &state->period_ns) != 0) ||
        (pwm_sysfs_read_attr_u32(ctx, "duty_cycle", &state->duty_cycle_ns) != 0) ||
        (pwm_sysfs_read_attr_u32(ctx, "enable", &enable_val) != 0)) {
        return -1;
    }

    state->enabled = (enable_val != 0U);
    state->duty_percent = pwm_value_to_percent(state->duty_cycle_ns,
                                               state->period_ns);
    state->polarity = ctx->configuration.polarity;

    if ((pwm_build_attr_path(path, sizeof(path), ctx->channel_path, "polarity") == 0) &&
        pwm_file_exists(path) &&
        (pwm_read_text(path, polarity_text, sizeof(polarity_text)) == 0)) {
        state->polarity = safe_string_compare(polarity_text, "inversed")
                              ? PWM_POLARITY_INVERSED
                              : PWM_POLARITY_NORMAL;
    }

    return 0;
}

static void pwm_sysfs_cleanup(pwm_device_context_t *ctx) {
    if (ctx->channel_path[0] != '\0') {
        (void)pwm_sysfs_write_attr_u32(ctx, "duty_cycle", 0U);
        (void)pwm_sysfs_write_attr_u32(ctx, "enable", 0U);
    }

    if (ctx->exported_by_us && (ctx->chip_path[0] != '\0')) {
        char unexport_path[PWM_ATTR_PATH_SIZE] = {0};
        if (pwm_build_attr_path(unexport_path, sizeof(unexport_path),
                                ctx->chip_path, "unexport") == 0) {
            (void)pwm_write_u32(unexport_path, ctx->configuration.channel);
        }
        ctx->exported_by_us = false;
    }
}

static int32_t pwm_sysfs_configure(pwm_device_context_t *ctx,
                                   const pwm_configuration_t *config) {
    uint32_t target_period;
    uint32_t target_duty;
    uint32_t current_duty = 0U;

    if (pwm_resolve_sysfs_base(config->chip_path, PWM_SYSFS_BASE,
                               ctx->chip_path, sizeof(ctx->chip_path)) != 0) {
        return -1;
    }

    if (!pwm_dir_exists(ctx->chip_path)) {
        errno = ENOENT;
        return -1;
    }

    if (!safe_sprintf(ctx->channel_path, sizeof(ctx->channel_path),
                      "%s/pwm%u", ctx->chip_path, config->channel)) {
        errno = ENAMETOOLONG;
        return -1;
    }

    if (!pwm_dir_exists(ctx->channel_path)) {
        char export_path[PWM_ATTR_PATH_SIZE] = {0};

        if (pwm_build_attr_path(export_path, sizeof(export_path),
                                ctx->chip_path, "export") != 0) {
            return -1;
        }
        if (pwm_write_u32(export_path, config->channel) != 0) {
            return -1;
        }
        ctx->exported_by_us = true;

        for (uint32_t attempt = 0U; attempt < PWM_EXPORT_RETRY_COUNT; attempt++) {
            if (pwm_dir_exists(ctx->channel_path)) {
                break;
            }
            usleep(PWM_EXPORT_RETRY_US);
        }

        if (!pwm_dir_exists(ctx->channel_path)) {
            errno = ENOENT;
            return -1;
        }
    }

    target_period = config->period_ns;
    if (target_period == 0U) {
        if (pwm_sysfs_read_attr_u32(ctx, "period", &target_period) != 0 ||
            target_period == 0U) {
            target_period = PWM_DEFAULT_PERIOD_NS;
        }
    }

    if (config->duty_cycle_ns > 0U) {
        target_duty = (config->duty_cycle_ns > target_period)
                          ? target_period
                          : config->duty_cycle_ns;
    } else {
        uint32_t pct = (config->duty_percent > 100U) ? 100U : config->duty_percent;
        target_duty = pwm_percent_to_value(target_period, pct);
    }

    /* Disable before polarity/reconfiguration to satisfy Linux PWM sysfs rules. */
    (void)pwm_sysfs_write_attr_u32(ctx, "enable", 0U);
    ctx->enabled = false;

    if (pwm_sysfs_set_polarity(ctx, config->polarity) != 0) {
        return -1;
    }

    if ((pwm_sysfs_read_attr_u32(ctx, "duty_cycle", &current_duty) == 0) &&
        (current_duty > target_period)) {
        if (pwm_sysfs_write_attr_u32(ctx, "duty_cycle", 0U) != 0) {
            return -1;
        }
    }

    if (pwm_sysfs_write_attr_u32(ctx, "period", target_period) != 0) {
        return -1;
    }
    ctx->period_ns = target_period;

    if (pwm_sysfs_set_duty_cycle(ctx, target_duty) != 0) {
        return -1;
    }

    return 0;
}

static const pwm_backend_ops_t pwm_sysfs_ops = {
    .configure = pwm_sysfs_configure,
    .set_period = pwm_sysfs_set_period,
    .set_duty_cycle = pwm_sysfs_set_duty_cycle,
    .set_duty_percent = pwm_sysfs_set_duty_percent,
    .set_polarity = pwm_sysfs_set_polarity,
    .set_enable = pwm_sysfs_set_enable,
    .get_state = pwm_sysfs_get_state,
    .cleanup = pwm_sysfs_cleanup
};

/*---------------------------------------------------------------------------
 * Linux LED Class Sysfs Backend (/sys/class/leds/<name>)
 *---------------------------------------------------------------------------*/

static int32_t pwm_led_write_attr_u32(const pwm_device_context_t *ctx,
                                      const char *attribute,
                                      uint32_t value) {
    char path[PWM_ATTR_PATH_SIZE] = {0};

    if (pwm_build_attr_path(path, sizeof(path), ctx->led_path, attribute) != 0) {
        return -1;
    }
    return pwm_write_u32(path, value);
}

static int32_t pwm_led_read_attr_u32(const pwm_device_context_t *ctx,
                                     const char *attribute,
                                     uint32_t *value) {
    char path[PWM_ATTR_PATH_SIZE] = {0};

    if (pwm_build_attr_path(path, sizeof(path), ctx->led_path, attribute) != 0) {
        return -1;
    }
    return pwm_read_u32(path, value);
}

static void pwm_led_extract_active_trigger(const char *trigger_line,
                                           char *active_out,
                                           size_t out_size) {
    const char *open_bracket;
    const char *close_bracket;
    size_t len;

    if ((trigger_line == NULL) || (active_out == NULL) || (out_size == 0U)) {
        return;
    }

    active_out[0] = '\0';
    open_bracket = strchr(trigger_line, '[');
    if (open_bracket == NULL) {
        return;
    }

    close_bracket = strchr(open_bracket + 1, ']');
    if (close_bracket == NULL) {
        return;
    }

    len = (size_t)(close_bracket - (open_bracket + 1));
    if (len >= out_size) {
        len = out_size - 1U;
    }
    memcpy(active_out, open_bracket + 1, len);
    active_out[len] = '\0';
}

static int32_t pwm_led_set_duty_percent(pwm_device_context_t *ctx,
                                        uint32_t percent) {
    uint32_t brightness;

    if (percent > 100U) {
        errno = EINVAL;
        return -1;
    }

    brightness = pwm_percent_to_value(ctx->max_brightness, percent);
    ctx->configured_brightness = brightness;
    ctx->duty_percent = percent;

    if (ctx->enabled) {
        if (pwm_led_write_attr_u32(ctx, "brightness", brightness) != 0) {
            return -1;
        }
    }

    return 0;
}

static int32_t pwm_led_set_duty_cycle(pwm_device_context_t *ctx,
                                      uint32_t duty_cycle_ns) {
    uint32_t percent;

    if (ctx->configuration.period_ns == 0U) {
        errno = ENOTSUP;
        return -1;
    }

    percent = pwm_value_to_percent(duty_cycle_ns, ctx->configuration.period_ns);
    return pwm_led_set_duty_percent(ctx, percent);
}

static int32_t pwm_led_set_period(pwm_device_context_t *ctx, uint32_t period_ns) {
    (void)ctx;
    (void)period_ns;
    errno = ENOTSUP;
    return -1;
}

static int32_t pwm_led_set_polarity(pwm_device_context_t *ctx,
                                    pwm_polarity_t polarity) {
    (void)ctx;
    (void)polarity;
    errno = ENOTSUP;
    return -1;
}

static int32_t pwm_led_set_enable(pwm_device_context_t *ctx, bool enable) {
    uint32_t target_brightness = enable ? ctx->configured_brightness : 0U;

    if (pwm_led_write_attr_u32(ctx, "brightness", target_brightness) != 0) {
        return -1;
    }

    ctx->enabled = enable;
    return 0;
}

static int32_t pwm_led_get_state(pwm_device_context_t *ctx, pwm_state_t *state) {
    uint32_t brightness = 0U;

    memset(state, 0, sizeof(*state));
    state->backend = PWM_BACKEND_LED_CLASS;
    state->max_brightness = ctx->max_brightness;

    if (pwm_led_read_attr_u32(ctx, "brightness", &brightness) != 0) {
        return -1;
    }

    state->brightness = brightness;
    state->duty_percent = pwm_value_to_percent(brightness, ctx->max_brightness);
    state->enabled = ctx->enabled;
    return 0;
}

static void pwm_led_cleanup(pwm_device_context_t *ctx) {
    if (ctx->led_path[0] == '\0') {
        return;
    }

    (void)pwm_led_write_attr_u32(ctx, "brightness", 0U);

    if (ctx->has_saved_trigger && (ctx->saved_trigger[0] != '\0')) {
        char trigger_path[PWM_ATTR_PATH_SIZE] = {0};
        if (pwm_build_attr_path(trigger_path, sizeof(trigger_path),
                                ctx->led_path, "trigger") == 0) {
            (void)pwm_write_text(trigger_path, ctx->saved_trigger);
        }
        ctx->has_saved_trigger = false;
    }
}

static int32_t pwm_led_configure(pwm_device_context_t *ctx,
                                 const pwm_configuration_t *config) {
    char brightness_path[PWM_ATTR_PATH_SIZE] = {0};
    char trigger_path[PWM_ATTR_PATH_SIZE] = {0};
    uint32_t pct;

    if (pwm_resolve_sysfs_base(config->led_path, PWM_LED_SYSFS_BASE,
                               ctx->led_path, sizeof(ctx->led_path)) != 0) {
        return -1;
    }

    if (!pwm_dir_exists(ctx->led_path)) {
        errno = ENOENT;
        return -1;
    }

    if (pwm_build_attr_path(brightness_path, sizeof(brightness_path),
                            ctx->led_path, "brightness") != 0 ||
        !pwm_file_exists(brightness_path)) {
        errno = ENOENT;
        return -1;
    }

    if (config->max_brightness > 0U) {
        ctx->max_brightness = config->max_brightness;
    } else if ((pwm_led_read_attr_u32(ctx, "max_brightness",
                                      &ctx->max_brightness) != 0) ||
               (ctx->max_brightness == 0U)) {
        errno = EINVAL;
        return -1;
    }

    if ((pwm_build_attr_path(trigger_path, sizeof(trigger_path),
                             ctx->led_path, "trigger") == 0) &&
        pwm_file_exists(trigger_path)) {
        char trigger_line[256] = {0};
        if (pwm_read_text(trigger_path, trigger_line, sizeof(trigger_line)) == 0) {
            pwm_led_extract_active_trigger(trigger_line, ctx->saved_trigger,
                                           sizeof(ctx->saved_trigger));
            if ((ctx->saved_trigger[0] != '\0') &&
                !safe_string_compare(ctx->saved_trigger, "none")) {
                ctx->has_saved_trigger = true;
                (void)pwm_write_text(trigger_path, "none");
            }
        }
    }

    pct = (config->duty_percent > 100U) ? 100U : config->duty_percent;
    ctx->duty_percent = pct;
    ctx->configured_brightness = pwm_percent_to_value(ctx->max_brightness, pct);
    ctx->enabled = false;

    if (pwm_led_write_attr_u32(ctx, "brightness", 0U) != 0) {
        return -1;
    }

    return 0;
}

static const pwm_backend_ops_t pwm_led_ops = {
    .configure = pwm_led_configure,
    .set_period = pwm_led_set_period,
    .set_duty_cycle = pwm_led_set_duty_cycle,
    .set_duty_percent = pwm_led_set_duty_percent,
    .set_polarity = pwm_led_set_polarity,
    .set_enable = pwm_led_set_enable,
    .get_state = pwm_led_get_state,
    .cleanup = pwm_led_cleanup
};

/*---------------------------------------------------------------------------
 * Plugin Device Entry Points
 *---------------------------------------------------------------------------*/

int32_t pwm_device_open(void *plugin_private_data, void **device_private_data) {
    pwm_device_context_t *context;

    (void)plugin_private_data;

    if (device_private_data == NULL) {
        return -1;
    }

    context = calloc(1, sizeof(*context));
    if (context == NULL) {
        return -1;
    }

    *device_private_data = context;
    return 0;
}

int32_t pwm_device_close(void *device_private_data) {
    pwm_device_context_t *context = device_private_data;

    if (context == NULL) {
        return -1;
    }

    if ((context->backend_ops != NULL) && (context->backend_ops->cleanup != NULL)) {
        context->backend_ops->cleanup(context);
    }

    free(context);
    return 0;
}

static pwm_backend_t pwm_select_backend(const pwm_configuration_t *config) {
    if (config->backend != PWM_BACKEND_AUTO) {
        return config->backend;
    }

    if (config->led_path[0] != '\0') {
        return PWM_BACKEND_LED_CLASS;
    }

    if (config->chip_path[0] != '\0') {
        return PWM_BACKEND_SYSFS;
    }

    return PWM_BACKEND_AUTO;
}

int32_t pwm_device_control(void *device_private_data,
                           uint32_t command,
                           void *argument) {
    pwm_device_context_t *context = device_private_data;

    if ((context == NULL) || (argument == NULL)) {
        errno = EINVAL;
        return -1;
    }

    if (command == PWM_COMMAND_SET_CONFIGURATION) {
        const pwm_configuration_t *config = argument;
        pwm_backend_t selected = pwm_select_backend(config);

        if ((context->backend_ops != NULL) &&
            (context->backend_ops->cleanup != NULL)) {
            context->backend_ops->cleanup(context);
        }

        memset(context, 0, sizeof(*context));
        memcpy(&context->configuration, config, sizeof(context->configuration));
        context->active_backend = selected;

        if (selected == PWM_BACKEND_SYSFS) {
            context->backend_ops = &pwm_sysfs_ops;
        } else if (selected == PWM_BACKEND_LED_CLASS) {
            context->backend_ops = &pwm_led_ops;
        } else {
            errno = EINVAL;
            return -1;
        }

        if (context->backend_ops->configure(context, config) != 0) {
            context->backend_ops = NULL;
            return -1;
        }

        context->configured = true;
        return 0;
    }

    if (!context->configured || (context->backend_ops == NULL)) {
        errno = EINVAL;
        return -1;
    }

    switch ((pwm_command_t)command) {
    case PWM_COMMAND_SET_PERIOD:
        return context->backend_ops->set_period(context, *(uint32_t *)argument);
    case PWM_COMMAND_SET_DUTY_CYCLE:
        return context->backend_ops->set_duty_cycle(context, *(uint32_t *)argument);
    case PWM_COMMAND_SET_DUTY_PERCENT:
        return context->backend_ops->set_duty_percent(context, *(uint32_t *)argument);
    case PWM_COMMAND_SET_POLARITY:
        return context->backend_ops->set_polarity(context,
                                                  *(pwm_polarity_t *)argument);
    case PWM_COMMAND_ENABLE:
        return context->backend_ops->set_enable(context, true);
    case PWM_COMMAND_DISABLE:
        return context->backend_ops->set_enable(context, false);
    case PWM_COMMAND_GET_STATE:
        return context->backend_ops->get_state(context, (pwm_state_t *)argument);
    default:
        errno = EINVAL;
        return -1;
    }
}

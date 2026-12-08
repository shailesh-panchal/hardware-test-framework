#include <time.h>
#include <stdlib.h>

#include "rtc-time-test.h"
#include "logger.h"
#include "test-operation.h"
#include "validation-export.h"
#include "validation-runtime.h"

static int32_t rtc_time_setup(void *context);
static int32_t rtc_time_execute(void *context);
static int32_t rtc_time_cleanup(void *context);

typedef struct {
    rtc_handle_t *rtc;
} rtc_time_context_t;

static rtc_time_context_t rtc_time_context = { .rtc = NULL };

static test_operations_t rtc_time_ops = {
    .setup = rtc_time_setup,
    .execute = rtc_time_execute,
    .cleanup = rtc_time_cleanup
};

static const validation_descriptor_t rtc_time_descriptor = {
    .name = "rtc_time_test",
    .context = &rtc_time_context,
    .ops = &rtc_time_ops
};

static time_t rtc_time_value_to_epoch(const struct rtc_time_value *value) {
    struct tm tm_value = {0};

    tm_value.tm_sec = (int)value->tm_sec;
    tm_value.tm_min = (int)value->tm_min;
    tm_value.tm_hour = (int)value->tm_hour;
    tm_value.tm_mday = (int)value->tm_mday;
    tm_value.tm_mon = (int)value->tm_mon;
    tm_value.tm_year = (int)value->tm_year;

    return timegm(&tm_value);
}

static int32_t rtc_time_setup(void *context) {
    rtc_time_context_t *ctx = context;
    rtc_configuration_t configuration = {0};

    if (ctx == NULL) {
        return -1;
    }

    ctx->rtc = validation_runtime_open_rtc("system_rtc", &configuration);
    if (ctx->rtc == NULL) {
        LOG_ERROR("RTC handle is NULL.");
        return -1;
    }

    LOG_INFO("RTC time validation setup completed.");
    return 0;
}

static int32_t rtc_time_execute(void *context) {
    rtc_time_context_t *ctx = context;
    struct rtc_time_value set_time = {
        .tm_sec = 0,
        .tm_min = 0,
        .tm_hour = 12,
        .tm_mday = 8,
        .tm_mon = 11,
        .tm_year = 126
    };

    if ((ctx == NULL) || (ctx->rtc == NULL)) {
        return -1;
    }

    LOG_INFO("RTC time validation started: setting RTC to 2026-12-08 12:00:00 UTC.");
    if (rtc_hal_set_time(ctx->rtc, &set_time) != 0) {
        LOG_ERROR("Failed to set RTC time.");
        return -1;
    }

    time_t expected_epoch = rtc_time_value_to_epoch(&set_time);

    for (uint32_t index = 1; index <= 3; index++) {
        struct timespec interval = { .tv_sec = 5, .tv_nsec = 0 };
        struct timespec remaining;

        while (nanosleep(&interval, &remaining) < 0) {
            interval = remaining;
        }

        struct rtc_time_value read_time = {0};
        if (rtc_hal_get_time(ctx->rtc, &read_time) != 0) {
            LOG_ERROR("Failed to read RTC time at check %u.", index);
            return -1;
        }

        expected_epoch += 5;
        time_t read_epoch = rtc_time_value_to_epoch(&read_time);

        if (read_epoch != expected_epoch) {
            LOG_ERROR("RTC time mismatch at check %u: expected %ld, got %ld.",
                      index, (long)expected_epoch, (long)read_epoch);
            return -1;
        }

        printf("RTC time check %u passed: RTC advanced by 5 seconds.", index);
    }

    LOG_INFO("RTC time validation passed.");
    return 0;
}

static int32_t rtc_time_cleanup(void *context) {
    rtc_time_context_t *ctx = context;

    if (ctx == NULL) {
        return -1;
    }

    if (ctx->rtc != NULL) {
        rtc_hal_close(ctx->rtc);
        ctx->rtc = NULL;
    }

    return 0;
}

int32_t rtc_time_test_register(validation_system_t *system) {
    if (system == NULL) {
        return -1;
    }

    return validation_system_register(system, rtc_time_descriptor.name);
}

VALIDATION_EXPORT(rtc_time)

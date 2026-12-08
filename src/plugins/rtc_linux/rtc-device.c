#include "rtc-device.h"

#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/rtc.h>

#define RTC_COMMAND_SET_CONFIGURATION 0U
#define RTC_COMMAND_SET_TIME          1U
#define RTC_COMMAND_GET_TIME          2U

struct rtc_device_context {
    int fd;
    rtc_device_configuration_t configuration;
};

int32_t rtc_device_open(void *plugin_private_data, void **device_private_data) {
    struct rtc_device_context *context;

    (void)plugin_private_data;
    if (device_private_data == NULL) {
        return -1;
    }

    context = calloc(1, sizeof(*context));
    if (context == NULL) {
        return -1;
    }

    context->fd = -1;
    *device_private_data = context;
    return 0;
}

int32_t rtc_device_close(void *device_private_data) {
    struct rtc_device_context *context = device_private_data;

    if (context == NULL) {
        return -1;
    }

    if (context->fd >= 0) {
        close(context->fd);
    }

    free(context);
    return 0;
}

int32_t rtc_device_read(void *device_private_data, void *buffer, uint32_t size) {
    (void)device_private_data;
    (void)buffer;
    (void)size;
    return -1;
}

int32_t rtc_device_write(void *device_private_data, const void *buffer, uint32_t size) {
    (void)device_private_data;
    (void)buffer;
    (void)size;
    return -1;
}

int32_t rtc_device_control(void *device_private_data, uint32_t command, void *argument) {
    struct rtc_device_context *context = device_private_data;

    if ((context == NULL) || (argument == NULL)) {
        return -1;
    }

    switch (command) {
    case RTC_COMMAND_SET_CONFIGURATION: {
        rtc_device_configuration_t *configuration = argument;

        if (configuration->device[0] == '\0') {
            return -1;
        }
        if (context->fd >= 0) {
            close(context->fd);
        }

        context->fd = open(configuration->device, O_RDWR);
        if (context->fd < 0) {
            return -1;
        }
        memcpy(&context->configuration, configuration, sizeof(context->configuration));
        return 0;
    }
    case RTC_COMMAND_SET_TIME: {
        struct rtc_time_value *value = argument;
        struct rtc_time rtc = {0};

        if (context->fd < 0) {
            return -1;
        }

        rtc.tm_sec = (int)value->tm_sec;
        rtc.tm_min = (int)value->tm_min;
        rtc.tm_hour = (int)value->tm_hour;
        rtc.tm_mday = (int)value->tm_mday;
        rtc.tm_mon = (int)value->tm_mon;
        rtc.tm_year = (int)value->tm_year;

        if (ioctl(context->fd, RTC_SET_TIME, &rtc) < 0) {
            return -1;
        }
        return 0;
    }
    case RTC_COMMAND_GET_TIME: {
        struct rtc_time_value *value = argument;
        struct rtc_time rtc = {0};

        if (context->fd < 0) {
            return -1;
        }
        if (ioctl(context->fd, RTC_RD_TIME, &rtc) < 0) {
            return -1;
        }

        value->tm_sec = (uint32_t)rtc.tm_sec;
        value->tm_min = (uint32_t)rtc.tm_min;
        value->tm_hour = (uint32_t)rtc.tm_hour;
        value->tm_mday = (uint32_t)rtc.tm_mday;
        value->tm_mon = (uint32_t)rtc.tm_mon;
        value->tm_year = (uint32_t)rtc.tm_year;
        return 0;
    }
    default:
        return -1;
    }
}

#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>

#include "logger.h"
#include "runtime.h"
#include "safe_string.h"
#include "validation-runtime.h"

/**
 * @brief Runtime framework context.
 *
 * This structure contains references to all active framework managers.
 * It provides a single access point for framework services during runtime.
 */
struct runtime_manager_t
{
    /**
     * Configuration Manager instance.
     */
    config_manager_t *config_manager;

    /**
     * Device Manager instance.
     */
    device_manager_t *device_manager;

    /**
     * Function Manager instance.
     */
    function_manager_t *function_manager;

    /**
     * Test Manager instance.
     */
    test_manager_t *test_manager;

    /**
     * Test Manager instance.
     */
    test_engine_t *test_engine;

    /**
     * Plugin Manager instance.
     */
    plugin_manager_t *plugin_manager;

};

static void runtime_manager_load_all_plugins(runtime_manager_t *runtime) {
    uint32_t binding_count = 0;

    if(runtime == NULL || runtime->plugin_manager == NULL ||
       runtime->config_manager == NULL) {
        return;
    }

    if(config_manager_get_platform_device_count(runtime->config_manager,
                                                &binding_count) != 0) {
        return;
    }

    platform_info_t platform = {0};
    if(config_manager_get_platform_info(runtime->config_manager, &platform) != 0) {
        return;
    }

    for(uint32_t binding_index = 0;
        binding_index < binding_count;
        binding_index++) {
        device_binding_t binding = {0};

        if(config_manager_get_platform_device_by_index(runtime->config_manager,
                                                       binding_index,
                                                       &binding) != 0 ||
           !binding.is_enabled) {
            continue;
        }

        if(plugin_manager_get(runtime->plugin_manager, binding.plugin) != NULL) {
            continue;
        }

        plugin_t *plugin = calloc(1, sizeof(plugin_t));
        if(plugin == NULL) {
            continue;
        }

        safe_string_copy(plugin->name,
                         binding.plugin,
                         sizeof(plugin->name));

        char plugin_directory[PLATFORM_PLUGIN_DIRECTORY_LENGTH];
        int32_t loaded = -1;

        if (platform.plugin_directory[0] != '\0') {
            safe_sprintf(plugin_directory, sizeof(plugin_directory),
                         "%s", platform.plugin_directory);
            loaded = plugin_manager_load(runtime->plugin_manager,
                                         plugin, plugin_directory);
        }

        if (loaded != 0) {
            safe_sprintf(plugin_directory, sizeof(plugin_directory),
                         "./build/src/plugins/%s", binding.plugin);
            loaded = plugin_manager_load(runtime->plugin_manager,
                                         plugin, plugin_directory);
        }

        if (loaded != 0) {
            safe_sprintf(plugin_directory, sizeof(plugin_directory),
                         "./src/plugins/%s", binding.plugin);
            loaded = plugin_manager_load(runtime->plugin_manager,
                                         plugin, plugin_directory);
        }

        if (loaded != 0) {
            safe_sprintf(plugin_directory, sizeof(plugin_directory),
                         "../build/src/plugins/%s", binding.plugin);
            loaded = plugin_manager_load(runtime->plugin_manager,
                                         plugin, plugin_directory);
        }

        if(loaded == 0 && plugin_manager_register(runtime->plugin_manager,
                                                  plugin) == 0) {
            continue;
        }

        free(plugin);
    }
}

runtime_manager_t* runtime_manager_init(const char *config_path){
    if(config_path == NULL)
        return NULL;

    runtime_manager_t *runtime = NULL;

    runtime = (runtime_manager_t *)malloc(sizeof(runtime_manager_t));

    if(runtime == NULL)
        return NULL;

    runtime->config_manager = config_manager_init(config_path);
    if(NULL == runtime->config_manager) {
        free(runtime);
        return NULL;
    }

    if(0 != config_manager_load(runtime->config_manager)) {
        printf("failed to load configuration\n");
        config_manager_deinit(runtime->config_manager);
        free(runtime);
        return NULL;
    }

    printf("Config Manager initialized with path: %s\n", config_path);

    runtime->device_manager = device_manager_init(runtime->config_manager);
    if(NULL == runtime->device_manager) {
        printf("failed to load configuration\n");
        config_manager_deinit(runtime->config_manager);
        free(runtime);
        return NULL;
    }

    runtime->function_manager = function_manager_init(runtime->config_manager,runtime->device_manager);
    if(NULL == runtime->function_manager) {
        printf("failed init the function manager\n");
        device_manager_deinit(runtime->device_manager);
        config_manager_deinit(runtime->config_manager);
        free(runtime);
        return NULL;
    }

    runtime->test_manager = test_manager_init(runtime->config_manager,runtime->function_manager);
    if(NULL == runtime->test_manager) {
        printf("failed to int the test manager\n");
        function_manager_deinit(runtime->function_manager); 
        device_manager_deinit(runtime->device_manager);
        config_manager_deinit(runtime->config_manager);
        free(runtime);
        return NULL;
    }

    runtime->test_engine = test_engine_init(runtime->test_manager,runtime->function_manager,runtime->device_manager);
    if(NULL == runtime->test_manager) {
        printf("failed to int the test manager\n");
        test_manager_deinit(runtime->test_manager);
        function_manager_deinit(runtime->function_manager);
        device_manager_deinit(runtime->device_manager);
        config_manager_deinit(runtime->config_manager);
        free(runtime);
        return NULL;
    }

    runtime->plugin_manager = plugin_manager_init();
    if(NULL == runtime->plugin_manager) {
        printf("failed to int the plugin manager\n");
        test_engine_deinit(runtime->test_engine);
        test_manager_deinit(runtime->test_manager);
        function_manager_deinit(runtime->function_manager);
        device_manager_deinit(runtime->device_manager);
        config_manager_deinit(runtime->config_manager);
        free(runtime);
        return NULL;
    }

    runtime_manager_load_all_plugins(runtime);
    validation_runtime_init(runtime);
    return runtime;
}

int32_t runtime_manager_deinit(runtime_manager_t *runtime){
    if(runtime == NULL)
        return -1;

    plugin_manager_deinit(runtime->plugin_manager);
    test_engine_deinit(runtime->test_engine);
    test_manager_deinit(runtime->test_manager);
    function_manager_deinit(runtime->function_manager);
    device_manager_deinit(runtime->device_manager);
    config_manager_deinit(runtime->config_manager);
    free(runtime);

    return 0;
}

config_manager_t* runtime_manager_get_config_manager(runtime_manager_t *runtime) {
    if(runtime == NULL)
        return NULL;

    return runtime->config_manager;
}
device_manager_t* runtime_manager_get_device_manager(runtime_manager_t *runtime) {
    if(runtime == NULL)
        return NULL;

    return runtime->device_manager;
}
function_manager_t* runtime_manager_get_function_manager(runtime_manager_t *runtime) {
    if(runtime == NULL)
        return NULL;

    return runtime->function_manager;
}
test_manager_t* runtime_manager_get_test_manager(runtime_manager_t *runtime) {
    if(runtime == NULL)
        return NULL;

    return runtime->test_manager;
}
test_engine_t* runtime_manager_get_test_engine(runtime_manager_t *runtime) {
    if(runtime == NULL)
        return NULL;

    return runtime->test_engine;
}
plugin_manager_t* runtime_manager_get_plugin_manager(runtime_manager_t *runtime){
    if(runtime == NULL)
        return NULL;

    return runtime->plugin_manager;
}
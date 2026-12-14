cmake_minimum_required(VERSION 3.16)

add_library(temperature_linux SHARED
    temperature-plugin.c
    temperature-device.c
)

target_include_directories(temperature_linux
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src
        ${PROJECT_SOURCE_DIR}/src/config
        ${PROJECT_SOURCE_DIR}/src/utils
        ${PROJECT_SOURCE_DIR}/src/hal/temperature
)

set_target_properties(temperature_linux PROPERTIES
    OUTPUT_NAME "temperature_linux"
    PREFIX ""
    SUFFIX ".so"
)

if(MSVC)
    target_compile_options(temperature_linux PRIVATE /W4)
else()
    target_compile_options(temperature_linux PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -fPIC
    )
endif()

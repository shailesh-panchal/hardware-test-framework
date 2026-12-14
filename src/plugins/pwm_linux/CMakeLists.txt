cmake_minimum_required(VERSION 3.16)

add_library(pwm_linux SHARED
    pwm-plugin.c
    pwm-device.c
)

target_include_directories(pwm_linux
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src
        ${PROJECT_SOURCE_DIR}/src/config
        ${PROJECT_SOURCE_DIR}/src/utils
        ${PROJECT_SOURCE_DIR}/src/hal/pwm
)

set_target_properties(pwm_linux PROPERTIES
    OUTPUT_NAME "pwm_linux"
    PREFIX ""
    SUFFIX ".so"
)

if(MSVC)
    target_compile_options(pwm_linux PRIVATE /W4)
else()
    target_compile_options(pwm_linux PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -fPIC
    )
endif()

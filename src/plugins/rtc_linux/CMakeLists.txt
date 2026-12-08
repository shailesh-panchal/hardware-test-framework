cmake_minimum_required(VERSION 3.16)

add_library(rtc_linux SHARED
    rtc-plugin.c
    rtc-device.c
)

target_include_directories(rtc_linux
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src
        ${PROJECT_SOURCE_DIR}/src/hal/rtc
)

set_target_properties(rtc_linux PROPERTIES
    OUTPUT_NAME "rtc_linux"
    PREFIX ""
    SUFFIX ".so"
)

if(MSVC)
    target_compile_options(rtc_linux PRIVATE /W4)
else()
    target_compile_options(rtc_linux PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -fPIC
    )
endif()

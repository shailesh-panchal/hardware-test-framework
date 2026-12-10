cmake_minimum_required(VERSION 3.16)

add_library(gyroscope_iio SHARED
    gyroscope-iio-plugin.c
    gyroscope-iio-device.c
)

target_include_directories(gyroscope_iio
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src
        ${PROJECT_SOURCE_DIR}/src/hal/gyroscope
)

set_target_properties(gyroscope_iio PROPERTIES
    OUTPUT_NAME "gyroscope_iio"
    PREFIX ""
    SUFFIX ".so"
)

if(MSVC)
    target_compile_options(gyroscope_iio PRIVATE /W4)
else()
    target_compile_options(gyroscope_iio PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -fPIC
    )
endif()

cmake_minimum_required(VERSION 3.16)

project(
    HardwareValidationFramework
    VERSION 1.0.0
    LANGUAGES C
)

# ---------------------------------------------------------------------------
# C Standard
# ---------------------------------------------------------------------------

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

# ---------------------------------------------------------------------------
# Build Type
# ---------------------------------------------------------------------------

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# ---------------------------------------------------------------------------
# Compiler Warnings
# ---------------------------------------------------------------------------

if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(
        -Wall
        -Wextra
        -Wpedantic
    )
endif()



# ---------------------------------------------------------------------------
# Output Directories
# ---------------------------------------------------------------------------

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)


# ---------------------------------------------------------------------------
# Validation Registry Generation
# ---------------------------------------------------------------------------

include(${PROJECT_SOURCE_DIR}/src/validation/cmake/GenerateValidationRegistry.cmake)
# ---------------------------------------------------------------------------
# Include Directories
# ---------------------------------------------------------------------------

include_directories(
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/src/config/
    ${PROJECT_SOURCE_DIR}/src/services/
    ${PROJECT_SOURCE_DIR}/src/utils
    ${PROJECT_SOURCE_DIR}/src/validation
    ${PROJECT_SOURCE_DIR}/src/validation/generated
    ${PROJECT_SOURCE_DIR}/src/validation/status_indication_test
    ${PROJECT_SOURCE_DIR}/src/validation/rtc_time_test
    ${PROJECT_SOURCE_DIR}/src/validation/pwm_led_test
    ${PROJECT_SOURCE_DIR}/src/validation/temperature_monitoring_test
    ${PROJECT_SOURCE_DIR}/src/hal/gpio
    ${PROJECT_SOURCE_DIR}/src/hal/rtc
    ${PROJECT_SOURCE_DIR}/src/hal/gyroscope
    ${PROJECT_SOURCE_DIR}/src/hal/pwm
    ${PROJECT_SOURCE_DIR}/src/hal/i2c
    ${PROJECT_SOURCE_DIR}/src/hal/temperature
    ${PROJECT_SOURCE_DIR}/third-party/cjson-1.7.19
)

# ---------------------------------------------------------------------------
# Source Files
# ---------------------------------------------------------------------------

file(GLOB_RECURSE APP_SOURCES
    src/cli/*.c
    src/common/*.c
    src/config/*.c
    src/hal/*.c
    src/services/*.c
    src/utils/*.c
    src/validation/*.c
    src/main.c
    third-party/cjson-1.7.19/*.c
)
# ---------------------------------------------------------------------------
# Generated Sources
# ---------------------------------------------------------------------------

list(APPEND APP_SOURCES

    ${PROJECT_SOURCE_DIR}/src/validation/generated/validation_registry.c
)
#----------------------------------------------------------------------------
# Plugins
#----------------------------------------------------------------------------

add_subdirectory(${PROJECT_SOURCE_DIR}/src/plugins/gpio_linux)
add_subdirectory(${PROJECT_SOURCE_DIR}/src/plugins/i2c_linux)
add_subdirectory(${PROJECT_SOURCE_DIR}/src/plugins/rtc_linux)
add_subdirectory(${PROJECT_SOURCE_DIR}/src/plugins/gyroscope_iio)
add_subdirectory(${PROJECT_SOURCE_DIR}/src/plugins/pwm_linux)
add_subdirectory(${PROJECT_SOURCE_DIR}/src/plugins/temperature_linux)

# ---------------------------------------------------------------------------
# Executable
# ---------------------------------------------------------------------------

add_executable(validator
    ${APP_SOURCES}
)

include_directories(
    ${CMAKE_SOURCE_DIR}/src/common
    ${CMAKE_SOURCE_DIR}/src/cli
)

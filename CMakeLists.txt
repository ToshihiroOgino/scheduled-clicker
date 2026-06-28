# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.2.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.2.0-a4)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if(EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico2_w CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(scheduled-clicker C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Read Wi-Fi credentials from .env and generate src/wifi_config.h from
set(ENV_FILE "${CMAKE_CURRENT_LIST_DIR}/.env")
if(NOT EXISTS ${ENV_FILE})
    message(
        FATAL_ERROR
        ".env not found. Copy .env.example to .env and fill in your Wi-Fi credentials."
    )
endif()
file(STRINGS ${ENV_FILE} ENV_LINES)
foreach(ENV_LINE ${ENV_LINES})
    if(ENV_LINE MATCHES "^([A-Za-z_][A-Za-z0-9_]*)=(.*)$")
        set(${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
    endif()
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${ENV_FILE})

configure_file(
    ${CMAKE_CURRENT_LIST_DIR}/src/wifi_config.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/wifi_config.h
    @ONLY
)

# Add executable. Default name is the project name, version 0.1

file(GLOB_RECURSE SOURCE_FILES ${CMAKE_CURRENT_LIST_DIR}/src/*.cpp)

add_executable(scheduled-clicker ${SOURCE_FILES})

pico_set_program_name(scheduled-clicker "scheduled-clicker")
pico_set_program_version(scheduled-clicker "0.1")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(scheduled-clicker 1)
pico_enable_stdio_usb(scheduled-clicker 0)

# Add the standard library to the build
target_link_libraries(scheduled-clicker pico_stdlib)

# Add the standard include files to the build
target_include_directories(
    scheduled-clicker
    PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src
    PRIVATE ${CMAKE_CURRENT_LIST_DIR}/opts
    PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated
)

# Add any user requested libraries
target_link_libraries(
    scheduled-clicker
    pico_cyw43_arch_lwip_threadsafe_background
    hardware_pwm
)

pico_add_extra_outputs(scheduled-clicker)

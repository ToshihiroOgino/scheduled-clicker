# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 23)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES ON)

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

# Allow try-catch for croncpp library, which is used for scheduling tasks
set(PICO_CXX_ENABLE_EXCEPTIONS 1)

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(scheduled-clicker C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Read all entries from .env and generate generated/env.h with one #define per entry
set(ENV_FILE "${CMAKE_CURRENT_LIST_DIR}/.env")
if(NOT EXISTS ${ENV_FILE})
    message(
        FATAL_ERROR
        ".env not found. Copy .env.example to .env and fill in your Wi-Fi credentials."
    )
endif()
file(STRINGS ${ENV_FILE} ENV_LINES)
set(ENV_HEADER_CONTENT "#pragma once\n\n")
foreach(ENV_LINE ${ENV_LINES})
    if(ENV_LINE MATCHES "^([A-Za-z_][A-Za-z0-9_]*)=\"?([^\"]*)\"?$")
        string(
            APPEND ENV_HEADER_CONTENT
            "#define ${CMAKE_MATCH_1} \"${CMAKE_MATCH_2}\"\n"
        )
    endif()
endforeach()
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/generated/env.h" ${ENV_HEADER_CONTENT})
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${ENV_FILE})

# ============================================================================
# Application code as a static library, shared by the app executable and the
# on-target unit tests (see test/). main.cpp is excluded so the test runner can
# provide its own main().
# ============================================================================

file(GLOB_RECURSE SOURCE_FILES ${CMAKE_CURRENT_LIST_DIR}/src/*.cpp)
list(REMOVE_ITEM SOURCE_FILES ${CMAKE_CURRENT_LIST_DIR}/src/main.cpp)
add_library(scheduled-clicker-lib STATIC ${SOURCE_FILES})

# Suppress the nlohmann::json warning about ABI compatibility
set_source_files_properties(
    ${CMAKE_CURRENT_LIST_DIR}/src/httpd/post_handler.cpp
    PROPERTIES COMPILE_OPTIONS "-Wno-psabi"
)

file(GLOB_RECURSE MODULE_FILES ${CMAKE_CURRENT_LIST_DIR}/src/*.cppm)
target_sources(
    scheduled-clicker-lib
    PUBLIC FILE_SET CXX_MODULES FILES ${MODULE_FILES}
)

pico_add_library(pico_httpd_content NOFLAG)
file(
    GLOB_RECURSE HTTP_FILES
    CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/content/*"
)
pico_set_lwip_httpd_content(pico_httpd_content INTERFACE ${HTTP_FILES})

# Include dirs are PUBLIC so both the app executable and the test target inherit
# them (source headers, lwIP opts, generated/env.h).
target_include_directories(
    scheduled-clicker-lib
    PUBLIC
        ${CMAKE_CURRENT_LIST_DIR}/src
        ${CMAKE_CURRENT_LIST_DIR}/opts
        ${CMAKE_CURRENT_BINARY_DIR}/generated
        ${CMAKE_CURRENT_BINARY_DIR}
)

include(FetchContent)

FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0
)
FetchContent_MakeAvailable(json)

FetchContent_Declare(
    croncpp
    GIT_REPOSITORY https://github.com/mariusbancila/croncpp.git
    GIT_TAG v2023.03.30
)
FetchContent_MakeAvailable(croncpp)

FetchContent_Declare(
    unity
    GIT_REPOSITORY https://github.com/throwtheswitch/unity.git
    GIT_TAG v2.7.0
)
FetchContent_MakeAvailable(unity)

# PUBLIC so linked libraries propagate to the app executable and the tests.
target_link_libraries(
    scheduled-clicker-lib
    PUBLIC
        pico_stdlib
        pico_cyw43_arch_lwip_threadsafe_background
        hardware_pwm
        hardware_watchdog
        pico_lwip_http
        pico_lwip_mdns
        pico_lwip_sntp
        pico_httpd_content
        nlohmann_json::nlohmann_json
        croncpp
)

# ============================================================================
# Application executable. Default name is the project name, version 0.1
# ============================================================================

add_executable(scheduled-clicker ${CMAKE_CURRENT_LIST_DIR}/src/main.cpp)
target_link_libraries(scheduled-clicker PRIVATE scheduled-clicker-lib)

pico_set_program_name(scheduled-clicker "scheduled-clicker")
pico_set_program_version(scheduled-clicker "0.1")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(scheduled-clicker 1)
pico_enable_stdio_usb(scheduled-clicker 0)

pico_add_extra_outputs(scheduled-clicker)

# ============================================================================
# On-target unit tests (Unity). Off by default; enable with -DBUILD_TESTS=ON.
# ============================================================================

option(BUILD_TESTS "Build on-target unit tests" OFF)
if(BUILD_TESTS)
    add_subdirectory(test)
endif()

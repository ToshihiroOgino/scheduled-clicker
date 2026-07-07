# ==========================================================================
#  lib/httpd : native Windows host build of the lwIP httpd server
# --------------------------------------------------------------------------
#  Goal: develop / iterate the HTTP server (CGI/SSI handlers in src/httpd.cpp
#  and the pages under content/) on the PC, using the SAME lwIP sources that
#  ship with the Pico SDK. Packets go over a real LAN adapter through the
#  lwip-contrib win32 "pcapif" port (WinPcap / Npcap).
#
#  Build (from this directory):
#      cmake -S . -B build -G Ninja
#      cmake --build build
#      ./build/httpd_host      (needs Npcap/WinPcap installed + Administrator)
# ==========================================================================
cmake_minimum_required(VERSION 3.18)

# --- Locate the Pico SDK (only to find its bundled lwIP), but build NATIVE ---
# pico_sdk_import.cmake preloads an ARM cross toolchain unless PICO_PLATFORM is
# "host". We reuse the project-root copy purely to resolve PICO_SDK_PATH.
set(PICO_PLATFORM host CACHE STRING "" FORCE)
include(${CMAKE_CURRENT_LIST_DIR}/../../pico_sdk_import.cmake)
# Drop the toolchain file the import preloaded so project() picks the host compiler.
unset(CMAKE_TOOLCHAIN_FILE CACHE)

project(httpd_host C CXX)

# WpdPack's pcap.h falls back to <sys/time.h> unless WIN32 is defined (Clang
# only predefines _WIN32). Define it so the Windows include path is taken.
add_compile_definitions(WIN32)

# Emit build/compile_commands.json for the clangd extension (see .clangd here).
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(LWIP_DIR "${PICO_SDK_PATH}/lib/lwip")
if(NOT EXISTS "${LWIP_DIR}/src/Filelists.cmake")
    message(FATAL_ERROR "lwIP not found at ${LWIP_DIR} (is PICO_SDK_PATH correct?)")
endif()

# --- WinPcap Developer Pack: use local copy, else download+extract once -------
# On a fresh checkout third_party/ is absent (git-ignored), so it is fetched
# automatically. On a machine that already has it, nothing is downloaded.
set(WPDPACK_DIR "${CMAKE_CURRENT_LIST_DIR}/third_party/WpdPack" CACHE PATH "" FORCE)
if(NOT EXISTS "${WPDPACK_DIR}/Include/pcap.h")
    set(_wpd_zip "${CMAKE_CURRENT_BINARY_DIR}/WpdPack_4_1_2.zip")
    message(STATUS "WpdPack not found - downloading WinPcap Developer Pack...")
    file(DOWNLOAD
        https://www.winpcap.org/install/bin/WpdPack_4_1_2.zip
        "${_wpd_zip}"
        SHOW_PROGRESS
        STATUS _wpd_status)
    list(GET _wpd_status 0 _wpd_code)
    if(NOT _wpd_code EQUAL 0)
        message(FATAL_ERROR "Failed to download WpdPack: ${_wpd_status}")
    endif()
    # The archive contains a top-level WpdPack/ folder -> extract into third_party/.
    file(ARCHIVE_EXTRACT
        INPUT "${_wpd_zip}"
        DESTINATION "${CMAKE_CURRENT_LIST_DIR}/third_party")
    message(STATUS "WpdPack extracted to ${WPDPACK_DIR}")
endif()

# --- Plain HTTP only for now: disable mbedTLS so CMakeCommon skips it ---------
set(LWIP_MBEDTLSDIR "${CMAKE_CURRENT_BINARY_DIR}/_no_mbedtls" CACHE PATH "" FORCE)

# --- include dirs: OUR dir first (lwipopts.h / lwipcfg.h), then lwIP + port ---
set(GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${GEN_DIR}")
set(LWIP_INCLUDE_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/opts"                  # lwipopts.h, lwipcfg.h
    "${GEN_DIR}"                                      # generated fsdata_content.c
    "${LWIP_DIR}/src/include"
    "${LWIP_DIR}/contrib"
    "${LWIP_DIR}/contrib/ports/win32"                # pcapif.h
    "${LWIP_DIR}/contrib/ports/win32/include"        # arch/cc.h
    "${CMAKE_CURRENT_LIST_DIR}/../../src"             # shared httpd.h / httpd.cpp
)

include(${LWIP_DIR}/contrib/ports/CMakeCommon.cmake)
include(${LWIP_DIR}/src/Filelists.cmake)
include(${LWIP_DIR}/contrib/Filelists.cmake)
include(${LWIP_DIR}/contrib/ports/win32/Filelists.cmake)

# CMakeCommon builds lwIP with -Werror and a GCC/MSVC-oriented warning set.
# Under host Clang the win32 port's #pragma pack headers trip -Wpragma-pack, so
# downgrade -Werror to warnings for the (third-party) lwIP targets only.
foreach(_lwip_tgt lwipcore lwipallapps lwipcontribportwindows
                  lwipcontribapps lwipcontribaddons lwipcontribexamples)
    if(TARGET ${_lwip_tgt})
        target_compile_options(${_lwip_tgt} PRIVATE -Wno-error)
    endif()
endforeach()

# --- makefsdata host tool -> convert content/ into a C filesystem image -------
add_executable(makefsdata ${lwipmakefsdata_SRCS})
target_include_directories(makefsdata PRIVATE ${LWIP_INCLUDE_DIRS})
target_link_libraries(makefsdata lwipcore lwipcontribportwindows)

set(CONTENT_DIR "${CMAKE_CURRENT_LIST_DIR}/../../content")
file(GLOB_RECURSE CONTENT_FILES CONFIGURE_DEPENDS "${CONTENT_DIR}/*")
add_custom_command(
    OUTPUT "${GEN_DIR}/fsdata_content.c"
    COMMAND $<TARGET_FILE:makefsdata> "${CONTENT_DIR}" -f:fsdata_content.c -e -11
    WORKING_DIRECTORY "${GEN_DIR}"
    DEPENDS makefsdata ${CONTENT_FILES}
    COMMENT "Generating httpd fsdata from content/"
    VERBATIM)
add_custom_target(gen_fsdata DEPENDS "${GEN_DIR}/fsdata_content.c")

# fs.c (built inside lwipallapps) does #include HTTPD_FSDATA_FILE ==
# "fsdata_content.c", so it must see GEN_DIR and be built after generation.
target_include_directories(lwipallapps PRIVATE "${GEN_DIR}")
add_dependencies(lwipallapps gen_fsdata)

# --- the host application: shared handlers + host network bring-up ------------
# Local host sources live under src/ (globbed recursively). httpd.cpp is shared
# with the Pico build and stays in the top-level src/.
file(GLOB_RECURSE HTTPD_HOST_SRCS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/src/*.c"
    "${CMAKE_CURRENT_LIST_DIR}/src/*.cpp")
add_executable(httpd_host
    ${HTTPD_HOST_SRCS}
    "${CMAKE_CURRENT_LIST_DIR}/../../src/httpd.cpp"
)
target_include_directories(httpd_host PRIVATE ${LWIP_INCLUDE_DIRS} "${WPDPACK_DIR}/Include")
target_compile_definitions(httpd_host PRIVATE ${LWIP_DEFINITIONS})
target_link_libraries(httpd_host lwipallapps lwipcontribportwindows lwipcore)

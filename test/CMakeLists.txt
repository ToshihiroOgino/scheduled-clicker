# On-target Unity test executable.
# Built only when -DBUILD_TESTS=ON is passed to CMake.
#
# The `unity` target and the FetchContent'd dependencies are declared in the
# top-level CMakeLists.txt. Here we just collect the test sources and link them
# against the application library (scheduled-clicker-lib) and Unity.

file(GLOB TEST_SOURCES ${CMAKE_CURRENT_LIST_DIR}/*.cpp)
add_executable(scheduled-clicker-tests ${TEST_SOURCES})

target_link_libraries(
    scheduled-clicker-tests
    PRIVATE
        scheduled-clicker-lib
        unity
)

pico_set_program_name(scheduled-clicker-tests "scheduled-clicker-tests")
pico_set_program_version(scheduled-clicker-tests "0.1")

# Enable USB CDC (in addition to UART) so test results can be read over the USB
# serial without wiring a UART adapter. The app itself keeps USB disabled; this
# is a test-target-only convenience.
pico_enable_stdio_uart(scheduled-clicker-tests 1)
pico_enable_stdio_usb(scheduled-clicker-tests 1)

pico_add_extra_outputs(scheduled-clicker-tests)

# ---------------------------------------------------------------------------
# Convenience target to build + flash the tests via a debug probe (SWD).
# Mirrors the "Flash" VS Code task: OpenOCD + cmsis-dap, programming the .elf
# and resetting so the tests start running immediately.
# Run with: ninja -C build flash-tests   (requires -DBUILD_TESTS=ON)
# USERHOME is inherited from the top-level CMakeLists.txt.
# ---------------------------------------------------------------------------
set(OPENOCD_DIR "${USERHOME}/.pico-sdk/openocd/0.12.0+dev")
if(WIN32)
    set(OPENOCD_BIN "${OPENOCD_DIR}/openocd.exe")
else()
    set(OPENOCD_BIN "${OPENOCD_DIR}/openocd")
endif()

add_custom_target(flash-tests
    COMMAND "${OPENOCD_BIN}"
            -s "${OPENOCD_DIR}/scripts"
            -f interface/cmsis-dap.cfg
            -f target/rp2350.cfg
            -c "adapter speed 5000; program \"$<TARGET_FILE:scheduled-clicker-tests>\" verify reset exit"
    DEPENDS scheduled-clicker-tests
    COMMENT "Flashing scheduled-clicker-tests via debug probe (OpenOCD)"
    VERBATIM
    USES_TERMINAL
)

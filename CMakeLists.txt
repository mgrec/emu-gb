cmake_minimum_required(VERSION 3.25)
project(emu-gb LANGUAGES CXX)

# Standard C++20 only (no compiler-specific extensions)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Debug by default when no build type is given
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# Compiler warnings
if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
    # Debug: report out-of-bounds accesses and undefined behaviour at runtime,
    # and stop the program at the first one (so a failing test really fails)
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()

# --- Emulator core (shared by the emulator and the tests) -------------------
# Add each new component .cpp file (cpu, ppu, timer...) to this list.
add_library(emu_core STATIC
    src/cartridge.cpp
    src/bus.cpp
    src/cpu.cpp
    src/timer.cpp
    src/ppu.cpp
    src/joypad.cpp
)
# Anything that links emu_core can #include "bus.h", "cartridge.h"...
target_include_directories(emu_core PUBLIC src)

# --- SDL3: window, graphics, sound and gamepads (the emulator only, not the core) ---
# Use an installed SDL3 when there is one (Homebrew on macOS); otherwise download
# and build it with the project (Windows CI, for example).
include(FetchContent)
if(APPLE)
    list(APPEND CMAKE_PREFIX_PATH /opt/homebrew /usr/local)
endif()
find_package(SDL3 CONFIG QUIET)
if(NOT SDL3_FOUND)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL3
        URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
        SYSTEM
    )
    FetchContent_MakeAvailable(SDL3)
endif()

# --- Emulator ---------------------------------------------------------------
add_executable(emu-gb
    src/main.cpp
)
target_link_libraries(emu-gb PRIVATE emu_core SDL3::SDL3)

# --- Unit tests (doctest) ---------------------------------------------------
FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG        v2.5.3
    GIT_SHALLOW    TRUE
    SYSTEM
)
FetchContent_MakeAvailable(doctest)

# Add each new test file to this list.
add_executable(emu-gb-tests
    tests/test_main.cpp
    tests/test_cartridge.cpp
    tests/test_bus.cpp
    tests/test_cpu.cpp
    tests/test_timer.cpp
    tests/test_ppu.cpp
    tests/test_joypad.cpp
)
target_link_libraries(emu-gb-tests PRIVATE emu_core doctest::doctest)

enable_testing()
add_test(NAME unit-tests COMMAND emu-gb-tests)

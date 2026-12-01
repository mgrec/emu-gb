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
)
# Anything that links emu_core can #include "bus.h", "cartridge.h"...
target_include_directories(emu_core PUBLIC src)

# --- Emulator ---------------------------------------------------------------
add_executable(emu-gb
    src/main.cpp
)
target_link_libraries(emu-gb PRIVATE emu_core)

# --- Unit tests (doctest) ---------------------------------------------------
include(FetchContent)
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
)
target_link_libraries(emu-gb-tests PRIVATE emu_core doctest::doctest)

enable_testing()
add_test(NAME unit-tests COMMAND emu-gb-tests)

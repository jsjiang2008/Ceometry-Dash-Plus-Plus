# CMake doesn't compile code itself. It reads this file and writes instructions
# for a build tool (Ninja here) into the build/ folder. 

# Refuse to run with a CMake older than 3.21 (newer features are used below).
cmake_minimum_required(VERSION 3.21)

# Name the project and say it is written in C++ (CXX means C++ in CMake).
project(CeometryDash LANGUAGES CXX)

# Build in release mode, optimize by default
# If no build type was chosen (it was empty before), use Release, which turns
# on compiler optimization (-O3). FORCE overwrites the empty value saved in
# build/CMakeCache.txt. CMAKE_CONFIGURATION_TYPES is only set by tools like
# Visual Studio that pick Debug/Release elsewhere, so this skips them.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Write build/compile_commands.json, a list of the exact compile command for
# every file. Editors (VS Code's C++ extension, clangd) read it for autocomplete
# and error highlighting.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Compile as C++20, and fail instead of quietly using an older standard.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- Download SDL3 ----------------------------------------------------------
# FetchContent downloads another project's source code during configure and
# builds it as part of this project, so SDL doesn't need to be installed.
include(FetchContent)

# Say where to get SDL3: version 3.2.0 from GitHub. GIT_SHALLOW downloads only
# that version, not the whole history, which is faster.
FetchContent_Declare(
    SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.2.0
    GIT_SHALLOW TRUE
)

# Actually download it (into build/_deps/) and add its build targets,
# including SDL3::SDL3, which is linked below.
FetchContent_MakeAvailable(SDL3)

# --- Game rules library -----------------------------------------------------
# The game's rules are compiled once into a library (ceometry_core) that both
# the game and the tests link, so the tests check the exact same code.
# A new .cpp file for the rules must be added to this list, or it won't be
# compiled. (Headers in include/ don't need listing.)
add_library(ceometry_core STATIC
    src/core/Player.cpp
    src/core/Level.cpp
    src/core/Collision.cpp
    src/core/Game.cpp
    src/core/Replay.cpp
    src/core/Observation.cpp
)

# Python loads its modules while it's already running, so the code has to work
# wherever it lands in memory. The first setting makes the library ready for
# that. The second keeps it fast: it promises that no other program will replace
# these functions, so the compiler can still optimize calls between them.
set_target_properties(ceometry_core PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    CXX_VISIBILITY_PRESET hidden
)

# Let the compiler look inside the include/ folder for #include statements.
# PUBLIC means anything that links ceometry_core gets this setting too.
target_include_directories(ceometry_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

# Note: no SDL here. The rules are plain C++, so tests, a headless simulator
# or a Python module can use them without a window library.

# --- The game ---------------------------------------------------------------
# The game program: main.cpp (window, input, timing) and Renderer.cpp (drawing)
# plus the rules library and SDL. Only the game links SDL.
add_executable(ceometry-dash
    src/app/main.cpp
    src/render/Renderer.cpp
)

# Lets main.cpp write #include "render/Renderer.hpp".
target_include_directories(ceometry-dash PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_link_libraries(ceometry-dash PRIVATE ceometry_core SDL3::SDL3)

# --- The simulator ----------------------------------------------------------
# Plays replays with no window. It only links the rules library, not SDL.
add_executable(ceometry-sim
    src/app/sim.cpp
)
target_link_libraries(ceometry-sim PRIVATE ceometry_core)

# Turn on compiler warnings so it points out likely mistakes.
# If compiler is...
#   GCC/Clang: -Wall -Wextra -Wpedantic   (common + extra + strict-standard warnings)
#   MSVC (Visual Studio's compiler): /W4  (its high warning level)
# PRIVATE means these flags apply only to that target, not to anything using it.
foreach(target IN ITEMS ceometry_core ceometry-dash ceometry-sim)
    target_compile_options(${target} PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
        $<$<CXX_COMPILER_ID:MSVC>:/W4>
    )
endforeach()

# --- Level files ------------------------------------------------------------
# Refresh level data on every build, even when no C++ files changed.
# A "custom target" runs a command instead of compiling code. This one copies
# levels/ next to the executable (build/levels/), so the game can find
# levels/first.level even when started from another folder.
#   ${CMAKE_COMMAND}                the cmake program itself; "cmake -E" runs
#                                   simple file commands that work on any OS
#   ${CMAKE_CURRENT_SOURCE_DIR}     this project's folder
#   $<TARGET_FILE_DIR:...>          the folder the game executable is built into
# VERBATIM makes CMake pass the paths exactly.
# Note: it only copies; deleting or renaming a level leaves an old copy in build/levels/.
add_custom_target(copy_levels
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/levels"
        "$<TARGET_FILE_DIR:ceometry-dash>/levels"
    VERBATIM
)

# Run copy_levels before building the game, every time it's built.
add_dependencies(ceometry-dash copy_levels)

# --- Tests ------------------------------------------------------------------
# Download GoogleTest (a C++ test library) the same way as SDL.
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(googletest)

# Turn on CTest, CMake's test runner: "ctest --test-dir build" runs every test.
enable_testing()

# The test program: test files plus the same rules library the game uses.
# GTest::gtest_main supplies main(), so test files only contain tests.
add_executable(ceometry-tests
    tests/PlayerTests.cpp
    tests/LevelTests.cpp
    tests/CollisionTests.cpp
    tests/GameTests.cpp
    tests/ReplayTests.cpp
    tests/ObservationTests.cpp
)
target_link_libraries(ceometry-tests PRIVATE ceometry_core GTest::gtest_main)
target_compile_options(ceometry-tests PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

# Tell the tests where tests/data/ is (a recorded level and its replays), so
# they work no matter which folder they're run from.
target_compile_definitions(ceometry-tests PRIVATE
    TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data"
)

# Find every TEST(...) in the test program and register it with CTest,
# so ctest lists and reports each test separately.
include(GoogleTest)
gtest_discover_tests(ceometry-tests)

# Also run the real ceometry-sim program once. The test passes if it returns 0.
add_test(NAME Simulator.PlaysARecordedRun
    COMMAND ceometry-sim
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/skyline_sprint.level"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/skyline_sprint_win.replay"
)

# --- Python module ----------------------------------------------------------
# Builds the "ceometry" module, so Python can run the game rules. If you only
# want the game, turn this off with: cmake -S . -B build -DCEOMETRY_PYTHON=OFF
option(CEOMETRY_PYTHON "Build the Python module" ON)

if(CEOMETRY_PYTHON)
    # Find Python and the headers needed to write modules for it.
    # (On Ubuntu the headers come from: sudo apt install python3-dev)
    find_package(Python 3.9 REQUIRED COMPONENTS Interpreter Development.Module)

    # pybind11 connects C++ and Python.
    FetchContent_Declare(
        pybind11                                               # the name we give it
        GIT_REPOSITORY https://github.com/pybind/pybind11.git  # where to download it from
        GIT_TAG v3.0.4                                         # which version
        GIT_SHALLOW TRUE                                       # skip the old history, so it's a smaller download
    )
    FetchContent_MakeAvailable(pybind11)                       # download it now and make it usable here

    # Creates build/ceometry.<python version>.so, which "import ceometry" loads.
    pybind11_add_module(ceometry python/bindings.cpp)      # turn bindings.cpp into a Python module
    target_link_libraries(ceometry PRIVATE ceometry_core)  # join in the game rules
    target_compile_options(ceometry PRIVATE                # turn on compiler warnings
        $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra>      # if the compiler is GCC or Clang
        $<$<CXX_COMPILER_ID:MSVC>:/W4>                     # if it's Microsoft's compiler
    )

    # Play the recorded win from Python too. PYTHONPATH tells Python which
    # folder to find the module in.
    add_test(NAME Python.PlaysARecordedRun                                      # add a test with this name to ctest
        COMMAND Python::Interpreter                                             # run python3 with:
            "${CMAKE_CURRENT_SOURCE_DIR}/python/play_replay.py"                 # the script
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/skyline_sprint.level"       # the level
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/skyline_sprint_win.replay"  # the replay
    )
    set_tests_properties(Python.PlaysARecordedRun PROPERTIES                    # change settings for that test
        ENVIRONMENT "PYTHONPATH=$<TARGET_FILE_DIR:ceometry>"                    # look for the module in the build folder
    )
endif()

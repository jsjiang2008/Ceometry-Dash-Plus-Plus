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

# --- The game ---------------------------------------------------------------
# Create a program called ceometry-dash from these .cpp files.
# A new .cpp file must be added to this list, or it won't be compiled.
# (Headers in include/ don't need listing.)
add_executable(ceometry-dash
    src/app/main.cpp
    src/core/Player.cpp
    src/core/Level.cpp
)

# Turn on compiler warnings so it points out likely mistakes.
# If compiler is...
#   GCC/Clang: -Wall -Wextra -Wpedantic   (common + extra + strict-standard warnings)
#   MSVC (Visual Studio's compiler): /W4  (its high warning level)
# PRIVATE means these flags apply only to this program, not to anything using it.
target_compile_options(ceometry-dash PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

# Let compiler look inside include/ folder for #include statements.
target_include_directories(ceometry-dash PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

# Link SDL3 into the game.
target_link_libraries(
    ceometry-dash PRIVATE SDL3::SDL3
)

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

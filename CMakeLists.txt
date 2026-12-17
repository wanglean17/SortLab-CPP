cmake_minimum_required(VERSION 3.25)

project(SortLab
    VERSION 1.0.1
    DESCRIPTION "Sorting algorithms laboratory: visualizer, benchmark and learning tool"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SORTLAB_BUILD_GUI   "Build the Qt 6 GUI application (sortlab_gui)" ON)
option(SORTLAB_BUILD_TESTS "Build GoogleTest unit tests (sortlab_tests)" ON)

# UTF-8 source/execution charset for everything (Cyrillic in UI and reports).
if(MSVC)
    add_compile_options(/utf-8)
endif()

# Project-wide warning set, applied only to our own targets (not third-party code).
add_library(sortlab_warnings INTERFACE)
add_library(SortLab::warnings ALIAS sortlab_warnings)
if(MSVC)
    target_compile_options(sortlab_warnings INTERFACE /W4 /permissive- /Zc:__cplusplus)
else()
    target_compile_options(sortlab_warnings INTERFACE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

add_subdirectory(src/core)
add_subdirectory(src/benchmark)
add_subdirectory(src/cli)

if(SORTLAB_BUILD_GUI)
    add_subdirectory(src/gui)
endif()

if(SORTLAB_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

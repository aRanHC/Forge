cmake_minimum_required(VERSION 3.20)
project(Forge VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# MSVC defaults to system codepage; force UTF-8 for source files
if(MSVC)
    add_compile_options("/utf-8")
endif()

find_package(Qt6 REQUIRED COMPONENTS Quick Widgets)

# Static library — shared core for all MODs
add_subdirectory(libs/mhr-engine)

# MOD executables
add_subdirectory(mods/item-editor)

# Tests (if GoogleTest available)
option(BUILD_TESTS "Build unit tests" ON)
if(BUILD_TESTS)
    include(FetchContent)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.14.0
    )
    FetchContent_MakeAvailable(googletest)
    enable_testing()
    add_subdirectory(tests)
endif()

cmake_minimum_required(VERSION 3.16)

project(fia_core LANGUAGES CXX)

include(FetchContent)
find_package(Threads REQUIRED)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(fia_core STATIC
    src/fia_core.cpp
)

target_include_directories(fia_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(fia_core PUBLIC Threads::Threads)
target_compile_options(fia_core PRIVATE -Wall -Wextra -Wpedantic -Werror)

enable_testing()

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.14.0
)
FetchContent_MakeAvailable(googletest)

add_executable(test_fia_core
    tests/test_fia_core.cpp
)
target_link_libraries(test_fia_core PRIVATE fia_core GTest::gtest_main)
target_compile_options(test_fia_core PRIVATE -Wall -Wextra -Wpedantic -Werror)

include(GoogleTest)
gtest_discover_tests(test_fia_core)

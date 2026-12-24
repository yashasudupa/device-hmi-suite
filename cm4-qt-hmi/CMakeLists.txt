cmake_minimum_required(VERSION 3.21)
project(cm4_qt_hmi LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Quick)
qt_standard_project_setup(REQUIRES 6.5)

# Reuse the Phase 0 static library without duplicating sources
if(NOT TARGET fia_core)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../shared-core ${CMAKE_CURRENT_BINARY_DIR}/fia_core_build)
endif()

qt_add_executable(cm4_qt_hmi
    src/main.cpp
    src/TelemetryBridge.hpp
    src/TelemetryBridge.cpp
    src/WireFrame.hpp
    src/TransportContracts.cpp
    src/SerialPort.cpp
)

if(CMAKE_CXX_FLAGS MATCHES "-fsanitize=thread")
    target_compile_options(cm4_qt_hmi PRIVATE -Wno-error=tsan)
endif()

target_compile_options(cm4_qt_hmi PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(cm4_qt_hmi PRIVATE fia_core Qt6::Quick)

add_executable(test_wire_frame
    tests/test_wire_frame.cpp
)
target_include_directories(test_wire_frame PRIVATE src)
target_link_libraries(test_wire_frame PRIVATE fia_core GTest::gtest_main)
target_compile_options(test_wire_frame PRIVATE -Wall -Wextra -Wpedantic -Werror)
include(GoogleTest)
gtest_discover_tests(test_wire_frame)

add_executable(test_uart_parser
    tests/test_uart_parser.cpp
)
target_include_directories(test_uart_parser PRIVATE src)
target_link_libraries(test_uart_parser PRIVATE fia_core GTest::gtest_main)
target_compile_options(test_uart_parser PRIVATE -Wall -Wextra -Wpedantic -Werror)
gtest_discover_tests(test_uart_parser)

qt_add_qml_module(cm4_qt_hmi
    URI FiaHmi
    VERSION 1.0
    QML_FILES qml/Main.qml
)
cmake_minimum_required(VERSION 3.16)

project(rk3506_environment_monitor VERSION 0.1.0 LANGUAGES C CXX)

option(BUILD_BOARD_APP "Build the Embedded Linux board application" ${UNIX})
option(BUILD_QT_APP "Build the Qt desktop application" OFF)
option(BUILD_TESTING "Build unit tests" ON)

add_library(protocol_common STATIC
    common/protocol/crc.c
    common/protocol/command_codec.c
    common/protocol/frame_codec.c
)

target_include_directories(protocol_common
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/common/protocol
)

target_compile_features(protocol_common PUBLIC c_std_11)

add_library(environment_simulator STATIC
    board/src/simulator/environment_simulator.c
)

target_include_directories(environment_simulator
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/board/include
)

target_compile_features(environment_simulator PUBLIC c_std_11)

if(MSVC)
    target_compile_options(protocol_common PRIVATE /W4)
else()
    target_compile_options(protocol_common PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(environment_simulator PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(MSVC)
    target_compile_options(environment_simulator PRIVATE /W4)
endif()

if(BUILD_TESTING)
    enable_testing()
endif()

if(BUILD_BOARD_APP AND UNIX)
    add_subdirectory(board)
endif()

if(BUILD_QT_APP)
    add_subdirectory(qt)
endif()

if(BUILD_TESTING)
    add_subdirectory(tests/unit)
endif()

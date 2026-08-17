add_library(board_monitor STATIC
    src/monitor/system_monitor.c
)

add_library(board_control STATIC
    src/drivers/backlight.c
    src/drivers/buzzer.c
    src/protocol/control_parser.c
    src/service/time_service.c
)

target_include_directories(board_monitor
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(board_monitor PUBLIC c_std_11)
target_compile_options(board_monitor PRIVATE -Wall -Wextra -Wpedantic)

target_include_directories(board_control
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(board_control PUBLIC protocol_common)
target_compile_features(board_control PUBLIC c_std_11)
target_compile_options(board_control PRIVATE -Wall -Wextra -Wpedantic)

add_executable(rk3506_app
    src/main.c
    src/app/app_config.c
    src/serial/serial_port.c
)

target_include_directories(rk3506_app
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(rk3506_app
    PRIVATE
        board_monitor
        board_control
        environment_simulator
        protocol_common
)

target_compile_features(rk3506_app PRIVATE c_std_11)
target_compile_options(rk3506_app PRIVATE -Wall -Wextra -Wpedantic)

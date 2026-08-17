add_executable(protocol_unit_tests test_protocol.c)
target_link_libraries(protocol_unit_tests PRIVATE protocol_common)
target_compile_features(protocol_unit_tests PRIVATE c_std_11)

if(MSVC)
    target_compile_options(protocol_unit_tests PRIVATE /W4)
else()
    target_compile_options(protocol_unit_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME protocol_unit_tests COMMAND protocol_unit_tests)

add_executable(simulator_unit_tests test_environment_simulator.c)
target_link_libraries(simulator_unit_tests PRIVATE environment_simulator)
target_compile_features(simulator_unit_tests PRIVATE c_std_11)

if(MSVC)
    target_compile_options(simulator_unit_tests PRIVATE /W4)
else()
    target_compile_options(simulator_unit_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME simulator_unit_tests COMMAND simulator_unit_tests)

if(UNIX)
    add_executable(system_monitor_tests test_system_monitor.c)
    target_link_libraries(system_monitor_tests PRIVATE board_monitor)
    target_compile_features(system_monitor_tests PRIVATE c_std_11)
    target_compile_options(system_monitor_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME system_monitor_tests COMMAND system_monitor_tests)

    add_executable(board_control_tests test_board_control.c)
    target_link_libraries(board_control_tests PRIVATE board_control)
    target_compile_features(board_control_tests PRIVATE c_std_11)
    target_compile_options(board_control_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME board_control_tests COMMAND board_control_tests)
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets SerialPort)

qt_standard_project_setup()

qt_add_executable(environment_monitor_qt
    app/main.cpp
    app/mainwindow.cpp
    app/mainwindow.h
    communication/protocoldecoder.cpp
    communication/protocoldecoder.h
)

target_include_directories(environment_monitor_qt
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/app
        ${CMAKE_CURRENT_SOURCE_DIR}/communication
        ${CMAKE_SOURCE_DIR}/common/protocol
)

target_link_libraries(environment_monitor_qt
    PRIVATE
        Qt6::Widgets
        Qt6::SerialPort
        protocol_common
        environment_simulator
)

target_compile_features(environment_monitor_qt PRIVATE cxx_std_17)

if(MSVC)
    target_compile_options(environment_monitor_qt PRIVATE /W4)
else()
    target_compile_options(environment_monitor_qt PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(BUILD_TESTING)
    qt_add_executable(qt_protocol_tests
        communication/protocoldecoder.cpp
        communication/protocoldecoder.h
        tests/test_protocoldecoder.cpp
    )
    target_include_directories(qt_protocol_tests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/communication
            ${CMAKE_SOURCE_DIR}/common/protocol
    )
    target_link_libraries(qt_protocol_tests
        PRIVATE
            Qt6::Core
            protocol_common
    )
    target_compile_features(qt_protocol_tests PRIVATE cxx_std_17)
    add_test(NAME qt_protocol_tests COMMAND qt_protocol_tests)
endif()

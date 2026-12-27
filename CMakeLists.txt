cmake_minimum_required(VERSION 3.22)
project(Tandem VERSION 0.1.0 LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

option(TANDEM_BUILD_DESKTOP "Build the JUCE app and plugins" ON)
option(TANDEM_BUILD_TESTS "Build the core tests" ON)

add_subdirectory(core)

if(TANDEM_BUILD_TESTS)
    enable_testing()
    add_executable(test_core tests/test_core.c)
    target_include_directories(test_core PRIVATE core/src)
    target_link_libraries(test_core PRIVATE tandem_core)
    add_test(NAME core COMMAND test_core)

    add_executable(test_fx tests/test_fx.c)
    target_link_libraries(test_fx PRIVATE tandem_fx)
    add_test(NAME fx COMMAND test_fx)

    add_executable(test_seq tests/test_seq.c)
    target_link_libraries(test_seq PRIVATE tandem_fx)
    add_test(NAME seq COMMAND test_seq)

    add_executable(render_demo tools/render_demo.c)
    target_link_libraries(render_demo PRIVATE tandem_core)
endif()

if(TANDEM_BUILD_DESKTOP)
    add_subdirectory(desktop)
endif()

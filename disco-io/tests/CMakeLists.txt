# =============================================================================
# disco-io/tests/CMakeLists.txt
# Unit tests for the disco_io static library (Google Test).
# =============================================================================

add_executable(disco_io_unit_tests
    test_protocol_parser.cpp
    test_state_buffer.cpp
    test_command_sender.cpp
    test_control_registry.cpp
    test_disco_io.cpp
)

target_link_libraries(disco_io_unit_tests
    PRIVATE
        disco_io
        GTest::gtest_main
)

if(MSVC)
    target_compile_options(disco_io_unit_tests PRIVATE
        /W4
        /wd4100
        /wd4996
    )
endif()

# Post-build: copy data/F-4E.json next to the unit test binary
add_custom_command(TARGET disco_io_unit_tests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:disco_io_unit_tests>/data"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/../data/F-4E.json"
        "$<TARGET_FILE_DIR:disco_io_unit_tests>/data/F-4E.json"
    COMMENT "Copying F-4E.json next to disco_io_unit_tests"
)

include(GoogleTest)
gtest_discover_tests(disco_io_unit_tests)

# =============================================================================
# disco-io/CMakeLists.txt
# Builds the disco_io static library and the disco_io_test console application.
# =============================================================================

cmake_minimum_required(VERSION 3.20)

# ---------------------------------------------------------------------------
# Guard: x64 Windows only
# ---------------------------------------------------------------------------
if(NOT WIN32)
    message(FATAL_ERROR "disco-io is Windows-only (DCS World requirement)")
endif()

if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "disco-io requires x64 build (CMAKE_SIZEOF_VOID_P == 4 detected)")
endif()

# ---------------------------------------------------------------------------
# disco_io — static library
# ---------------------------------------------------------------------------

add_library(disco_io STATIC
    src/state_buffer.cpp
    src/protocol_parser.cpp
    src/udp_receiver.cpp
    src/command_sender.cpp
    src/control_registry.cpp
    src/disco_io.cpp
)

target_include_directories(disco_io PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(disco_io PUBLIC cxx_std_20)

# nlohmann_json is fetched by the parent project (cmake/dependencies.cmake)
# ws2_32 is the Windows Sockets library
target_link_libraries(disco_io
    PUBLIC
        nlohmann_json::nlohmann_json
    PRIVATE
        ws2_32
)

if(MSVC)
    target_compile_options(disco_io PRIVATE
        /W4
        /wd4100   # unreferenced formal parameter (common in headers)
        /wd4996   # 'deprecated' warnings (inet_addr, etc.)
    )
else()
    target_compile_options(disco_io PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
# disco_io_test — standalone console test application
# ---------------------------------------------------------------------------

add_executable(disco_io_test
    test_app/main.cpp
)

target_link_libraries(disco_io_test PRIVATE disco_io)

if(MSVC)
    target_compile_options(disco_io_test PRIVATE
        /W4
        /wd4100
        /wd4996
    )
endif()

# Post-build: copy data/F-4E.json next to the test executable
add_custom_command(TARGET disco_io_test POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:disco_io_test>/data"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/data/F-4E.json"
        "$<TARGET_FILE_DIR:disco_io_test>/data/F-4E.json"
    COMMENT "Copying F-4E.json next to disco_io_test"
)

# ---------------------------------------------------------------------------
# Unit tests (gated by DISCO_BUILD_IO_TESTS or the parent DISCO_BUILD_TESTS)
# ---------------------------------------------------------------------------

option(DISCO_BUILD_IO_TESTS "Build disco-io unit tests" ${DISCO_BUILD_TESTS})

if(DISCO_BUILD_IO_TESTS)
    if(NOT TARGET gtest_main)
        message(FATAL_ERROR
            "disco-io unit tests require Google Test. "
            "Enable DISCO_BUILD_TESTS in the root CMakeLists.txt first.")
    endif()

    add_subdirectory(tests)
endif()

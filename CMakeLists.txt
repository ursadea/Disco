# ========================================
# Jester Voice Control System
# Main CMake Configuration
# ========================================

cmake_minimum_required(VERSION 3.20)

# ========================================
# Platform Configuration (DCS World requires x64)
# ========================================
# DCS World 2.9.2+ only runs on x64 Windows
# This check MUST happen AFTER project() call

# Set policy to allow older subproject minimum versions (CMake 4.x compatibility)
set(CMAKE_POLICY_VERSION_MINIMUM 2.8)

# Allow older minimum versions in subprojects (for nlohmann/json)
if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.27")
    cmake_policy(SET CMP0150 OLD)
endif()

# Enable Hot Reload for MSVC compilers if supported
if (POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

# Set default build type for single-config generators (Ninja, Makefiles, etc.)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    message(STATUS "Setting build type to 'Release' as none was specified")
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Choose the type of build" FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "MinSizeRel" "RelWithDebInfo")
endif()

project("JesterVoiceControlSystem" 
    VERSION 1.0.0 
    DESCRIPTION "Voice Control System for DCS World"
    LANGUAGES CXX
)

# ========================================
# x64 Architecture Verification
# ========================================
# MUST be after project() call when CMAKE_SIZEOF_VOID_P is available
if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    message("")
    message("╔════════════════════════════════════════════════════════════════════╗")
    message("║                     CONFIGURATION ERROR                            ║")
    message("╚════════════════════════════════════════════════════════════════════╝")
    message("")
    message("DCS World requires x64 (64-bit) build.")
    message("Current build is x86 (32-bit).")
    message("")
    message("Current Generator: ${CMAKE_GENERATOR}")
    message("Pointer Size:      ${CMAKE_SIZEOF_VOID_P} bytes (should be 8)")
    message("")

    if(CMAKE_GENERATOR MATCHES "Visual Studio")
        message("SOLUTION for Visual Studio generator:")
        message("  Add -A x64 flag to your cmake command:")
        message("  cmake -B build -G \"${CMAKE_GENERATOR}\" -A x64")
        message("")
        message("OR use the configure script:")
        message("  .\\configure.ps1")
        message("")
    elseif(CMAKE_GENERATOR MATCHES "Ninja")
        message("SOLUTION for Ninja generator:")
        message("  Ninja requires x64 Native Tools Command Prompt")
        message("")
        message("  Steps:")
        message("    1. Close this terminal")
        message("    2. Open 'x64 Native Tools Command Prompt for VS 2026'")
        message("    3. Navigate to: ${CMAKE_SOURCE_DIR}")
        message("    4. Run: .\\configure.ps1 -Generator Ninja")
        message("")
        message("  OR use Visual Studio generator (easier):")
        message("    .\\configure.ps1")
        message("")
    else()
        message("SOLUTION:")
        message("  Use the provided configuration script:")
        message("  .\\configure.ps1")
        message("")
    endif()

    message("Quick Start:")
    message("  .\\quick-build.ps1")
    message("")
    message(FATAL_ERROR "Build halted: x86 architecture not supported")
endif()

# Verify we got x64
if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(STATUS "x64 architecture verified ✓")
endif()


# C++ Standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# ========================================
# Build Options
# ========================================
option(JESTER_BUILD_TESTS "Build test executables" ON)
option(JESTER_BUILD_AUDIO "Build audio subsystem (miniaudio)" ON)
# Note: ASR and TTS will be provided by Lean JVE (Phase 1)
# option(JESTER_BUILD_ASR "Build ASR subsystem" OFF) - Removed, use JVE
# option(JESTER_BUILD_TTS "Build TTS subsystem" OFF) - Removed, use JVE
option(JESTER_DOWNLOAD_MODELS "Automatically download AI models" ON)
option(JESTER_USE_GPU "Enable GPU acceleration (CUDA/DirectML)" OFF)

# ========================================
# Include Dependency Management
# ========================================
message(STATUS "")
message(STATUS "╔════════════════════════════════════════════╗")
message(STATUS "║  Jester Voice Control System v${PROJECT_VERSION}  ║")
message(STATUS "╚════════════════════════════════════════════╝")
message(STATUS "")
message(STATUS "Platform Configuration:")
message(STATUS "  • Architecture: ${CMAKE_SYSTEM_PROCESSOR}")
message(STATUS "  • Pointer Size: ${CMAKE_SIZEOF_VOID_P} bytes (${CMAKE_SIZEOF_VOID_P}x8 = ${CMAKE_SIZEOF_VOID_P}0-bit)")
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(STATUS "  • Target:       x64 ✓")
elseif(CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(STATUS "  • Target:       x86 ✗ (DCS World requires x64)")
endif()
message(STATUS "")

include(cmake/dependencies.cmake)

# ========================================
# Testing Framework (Google Test)
# ========================================
if(JESTER_BUILD_TESTS)
    message(STATUS "Configuring Google Test...")
    include(FetchContent)

    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.14.0
        GIT_SHALLOW TRUE
    )

    # Prevent GoogleTest from overriding our compiler/linker options
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)

    FetchContent_MakeAvailable(googletest)

    enable_testing()
    include(GoogleTest)

    message(STATUS "  ✓ Google Test configured")
else()
    message(STATUS "  ⊘ Tests disabled (JESTER_BUILD_TESTS=OFF)")
endif()

# ========================================
# Voice Engine (Lean JVE)
# ========================================
# Lean JVE provides TTS (Text-to-Speech) and ASR (Automatic Speech Recognition)
# using Sherpa-ONNX with Piper models for TTS and Zipformer for ASR
add_subdirectory(lean_jve)
message(STATUS "Lean JVE integrated: TTS + ASR available")
# ========================================

# ========================================
# Source Files
# ========================================
set(CORE_SOURCES
    src/core/application.cpp
    src/core/config_manager.cpp
    src/core/log_manager.cpp
    src/core/event_bus.cpp
)

set(CORE_HEADERS
    src/core/application.h
    src/core/config_manager.h
    src/core/log_manager.h
    src/core/event_bus.h
    src/core/types.h
)

set(CONVERSATION_SOURCES
    src/conversation/intent.cpp
    src/conversation/pattern_matcher.cpp
    src/conversation/conversation_context.cpp
    src/conversation/intent_resolver.cpp
    src/conversation/conversation_manager.cpp
    src/conversation/pattern_loader.cpp
    src/conversation/conversation_subsystem.cpp
)

set(CONVERSATION_HEADERS
    src/conversation/intent.h
    src/conversation/pattern_matcher.h
    src/conversation/conversation_context.h
    src/conversation/intent_resolver.h
    src/conversation/conversation_manager.h
    src/conversation/pattern_loader.h
    src/conversation/conversation_subsystem.h
)

set(DCS_SOURCES
    src/dcs/dcs_connection.cpp
    src/dcs/dcs_state.cpp
    src/dcs/dcs_manager.cpp
    src/dcs/mock_dcs_connection.cpp
    src/dcs/control_definitions.cpp
)

set(DCS_HEADERS
    src/dcs/dcs_connection.h
    src/dcs/dcs_state.h
    src/dcs/dcs_manager.h
    src/dcs/mock_dcs_connection.h
    src/dcs/control_definitions.h
)

set(UI_SOURCES
    src/ui/nuklear_ui.cpp
    src/ui/ui_manager.cpp
)

set(UI_HEADERS
    src/ui/nuklear_ui.h
    src/ui/ui_manager.h
    src/ui/nuklear.h
    src/ui/nuklear_gdi.h
)

set(AUDIO_SOURCES
    src/audio/miniaudio_impl.cpp       # MUST be first - compiles miniaudio
    src/audio/audio_device_manager.cpp
    src/audio/audio_input.cpp
    src/audio/audio_output.cpp
    src/audio/audio_manager.cpp
)

set(AUDIO_HEADERS
    src/audio/audio_device_manager.h
    src/audio/audio_input.h
    src/audio/audio_output.h
    src/audio/audio_manager.h
)

set(ASR_SOURCES
    src/asr/mock_asr_engine.cpp
    src/asr/asr_manager.cpp
)

set(ASR_HEADERS
    src/asr/asr_result.h
    src/asr/asr_engine.h
    src/asr/mock_asr_engine.h
    src/asr/asr_manager.h
)

set(AI_MONITOR_SOURCES
    src/ai_monitor/ai_crew_monitor.cpp
)

set(AI_MONITOR_HEADERS
    src/ai_monitor/ai_activity_state.h
    src/ai_monitor/ai_crew_monitor.h
)

set(MODES_SOURCES
    src/modes/mode_handler.cpp
    src/modes/direct_control_mode.cpp
)

set(MODES_HEADERS
    src/modes/mode_handler.h
    src/modes/direct_control_mode.h
)

set(AIRCRAFT_SOURCES
    src/aircraft/aircraft_factory.cpp
    src/aircraft/f4e_module.cpp
)

set(AIRCRAFT_HEADERS
    src/aircraft/aircraft_module.h
    src/aircraft/f4e_module.h
)

set(TTS_SOURCES
    src/tts/mock_tts_engine.cpp
    src/tts/tts_manager.cpp
)

set(TTS_HEADERS
    src/tts/tts_result.h
    src/tts/tts_engine.h
    src/tts/mock_tts_engine.h
    src/tts/tts_manager.h
)

# Piper TTS engine removed - will be replaced by Lean JVE
# Mock TTS engine remains for testing

# ========================================
# Main Executable
# ========================================
add_executable(JesterVoiceControlSystem 
    "JesterVoiceControlSystem.cpp" 
    "JesterVoiceControlSystem.h"
    ${CORE_SOURCES}
    ${CORE_HEADERS}
    ${CONVERSATION_SOURCES}
    ${CONVERSATION_HEADERS}
    ${DCS_SOURCES}
    ${DCS_HEADERS}
    ${UI_SOURCES}
    ${UI_HEADERS}
    ${ASR_SOURCES}
    ${ASR_HEADERS}
    ${AI_MONITOR_SOURCES}
    ${AI_MONITOR_HEADERS}
    ${MODES_SOURCES}
    ${MODES_HEADERS}
    ${AIRCRAFT_SOURCES}
    ${AIRCRAFT_HEADERS}
    ${TTS_SOURCES}
    ${TTS_HEADERS}
)

# Conditionally add audio sources if enabled
if(JESTER_BUILD_AUDIO AND MINIAUDIO_FOUND)
    target_sources(JesterVoiceControlSystem PRIVATE
        ${AUDIO_SOURCES}
        ${AUDIO_HEADERS}
    )
    target_compile_definitions(JesterVoiceControlSystem PRIVATE JESTER_HAS_AUDIO=1)

    # Add miniaudio include directory
    target_include_directories(JesterVoiceControlSystem PRIVATE 
        ${CMAKE_SOURCE_DIR}/external/miniaudio)
endif()

# ONNX Runtime removed - will be provided by Lean JVE
# JVE will handle model loading and inference

target_include_directories(JesterVoiceControlSystem PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Link core libraries
target_link_libraries(JesterVoiceControlSystem PRIVATE 
    nlohmann_json::nlohmann_json
    lean_jve  # Lean JVE: TTS + ASR
)

# No audio library linking needed - miniaudio is header-only!

# Link Windows libraries for UI and Audio
if(WIN32)
    target_link_libraries(JesterVoiceControlSystem PRIVATE gdi32 user32 msimg32 ws2_32)
    # Add Windows multimedia libraries for miniaudio
    if(JESTER_BUILD_AUDIO AND MINIAUDIO_FOUND)
        target_link_libraries(JesterVoiceControlSystem PRIVATE winmm ole32)
    endif()
endif()

# Compiler warnings
if(MSVC)
    target_compile_options(JesterVoiceControlSystem PRIVATE 
        /W4
        /wd4996  # Disable 'unsafe' function warnings (localtime, vsprintf, fopen)
        /wd5054  # Disable enum bitwise operation warnings (nuklear)
        /wd4244  # Disable conversion warnings (nuklear)
        /wd4100  # Disable unreferenced parameter warnings
        /wd4101  # Disable unreferenced local variable warnings
        /wd4838  # Disable narrowing conversion warnings (nuklear)
        /wd4505  # Disable unreferenced function warnings (nuklear)
        /wd4701  # Disable potentially uninitialized variable warnings (nuklear)
    )
else()
    target_compile_options(JesterVoiceControlSystem PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Install
install(TARGETS JesterVoiceControlSystem DESTINATION bin)
install(DIRECTORY data/ DESTINATION data)

# Optional: Build conversation demo
option(BUILD_DEMOS "Build demonstration programs" ON)
if(BUILD_DEMOS)
    add_executable(conversation_demo
        tests/conversation_demo.cpp
        ${CONVERSATION_SOURCES}
        ${CONVERSATION_HEADERS}
    )

    target_include_directories(conversation_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(conversation_demo PRIVATE nlohmann_json::nlohmann_json)

    if(MSVC)
        target_compile_options(conversation_demo PRIVATE /W4)
    else()
        target_compile_options(conversation_demo PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    install(TARGETS conversation_demo DESTINATION bin)

    # Modes demo
    add_executable(modes_demo
        tests/modes_demo.cpp
        ${MODES_SOURCES}
        ${MODES_HEADERS}
        ${AIRCRAFT_SOURCES}
        ${AIRCRAFT_HEADERS}
        ${DCS_SOURCES}
        ${DCS_HEADERS}
        ${CONVERSATION_SOURCES}
        ${CONVERSATION_HEADERS}
        ${CORE_SOURCES}
        ${CORE_HEADERS}
    )

    target_include_directories(modes_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(modes_demo PRIVATE nlohmann_json::nlohmann_json)

    if(MSVC)
        target_compile_options(modes_demo PRIVATE /W4)
    else()
        target_compile_options(modes_demo PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    install(TARGETS modes_demo DESTINATION bin)

    # Aircraft module test (with live DCS connection)
    add_executable(aircraft_test
        tests/aircraft_test.cpp
        ${AIRCRAFT_SOURCES}
        ${AIRCRAFT_HEADERS}
        ${DCS_SOURCES}
        ${DCS_HEADERS}
        ${CORE_SOURCES}
        ${CORE_HEADERS}
    )

    target_include_directories(aircraft_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(aircraft_test PRIVATE nlohmann_json::nlohmann_json ws2_32)

    if(MSVC)
        target_compile_options(aircraft_test PRIVATE /W4)
    else()
        target_compile_options(aircraft_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    install(TARGETS aircraft_test DESTINATION bin)

    # DCS demo

    # DCS integration demo
    add_executable(dcs_demo
        tests/dcs_demo.cpp
        ${DCS_SOURCES}
        ${DCS_HEADERS}
        ${CORE_SOURCES}
        ${CORE_HEADERS}
    )

    target_include_directories(dcs_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(dcs_demo PRIVATE nlohmann_json::nlohmann_json)

    if(MSVC)
        target_compile_options(dcs_demo PRIVATE /W4)
    else()
        target_compile_options(dcs_demo PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    install(TARGETS dcs_demo DESTINATION bin)

    # UI demo
    add_executable(ui_demo
        tests/ui_demo.cpp
        ${UI_SOURCES}
        ${UI_HEADERS}
    )

    target_include_directories(ui_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

    if(MSVC)
        target_compile_options(ui_demo PRIVATE /W4)
        target_link_libraries(ui_demo PRIVATE gdi32 user32 msimg32)
    else()
        target_compile_options(ui_demo PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    install(TARGETS ui_demo DESTINATION bin)

    # Audio demo
    if(JESTER_BUILD_AUDIO AND MINIAUDIO_FOUND)
        add_executable(audio_demo
            tests/audio_demo.cpp
            ${AUDIO_SOURCES}
            ${AUDIO_HEADERS}
            ${CORE_SOURCES}
            ${CORE_HEADERS}
        )

        target_include_directories(audio_demo PRIVATE 
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_SOURCE_DIR}/external/miniaudio)
        target_link_libraries(audio_demo PRIVATE nlohmann_json::nlohmann_json)
        target_compile_definitions(audio_demo PRIVATE JESTER_HAS_AUDIO=1)

        if(MSVC)
            target_compile_options(audio_demo PRIVATE /W4)
        else()
            target_compile_options(audio_demo PRIVATE -Wall -Wextra -Wpedantic)
        endif()

        install(TARGETS audio_demo DESTINATION bin)

        # miniaudio test program
        add_executable(test_miniaudio
            tests/test_miniaudio.cpp
            ${AUDIO_SOURCES}
            ${AUDIO_HEADERS}
            ${CORE_SOURCES}
            ${CORE_HEADERS}
        )

        target_include_directories(test_miniaudio PRIVATE 
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_SOURCE_DIR}/external/miniaudio)
        target_link_libraries(test_miniaudio PRIVATE nlohmann_json::nlohmann_json)
        target_compile_definitions(test_miniaudio PRIVATE JESTER_HAS_AUDIO=1)

        if(MSVC)
            target_compile_options(test_miniaudio PRIVATE /W4)
        else()
            target_compile_options(test_miniaudio PRIVATE -Wall -Wextra -Wpedantic)
        endif()

        message(STATUS "  • audio_demo:       ✓ Enabled")
        message(STATUS "  • test_miniaudio:   ✓ Enabled")
    else()
        message(STATUS "Skipping audio demos (audio subsystem not enabled)")
    endif()

    # ASR demo
    add_executable(asr_demo
        tests/asr_demo.cpp
        ${ASR_SOURCES}
        ${ASR_HEADERS}
        ${CORE_SOURCES}
        ${CORE_HEADERS}
    )

    target_include_directories(asr_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(asr_demo PRIVATE nlohmann_json::nlohmann_json)

    if(MSVC)
        target_compile_options(asr_demo PRIVATE /W4)
    else()
        target_compile_options(asr_demo PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    install(TARGETS asr_demo DESTINATION bin)

    # AI Monitor demo
    add_executable(ai_monitor_demo
        tests/ai_monitor_demo.cpp
        ${AI_MONITOR_SOURCES}
        ${AI_MONITOR_HEADERS}
        ${DCS_SOURCES}
        ${DCS_HEADERS}
        ${CORE_SOURCES}
        ${CORE_HEADERS}
    )

    target_include_directories(ai_monitor_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(ai_monitor_demo PRIVATE nlohmann_json::nlohmann_json)

    if(WIN32)
        target_link_libraries(ai_monitor_demo PRIVATE ws2_32)
    endif()

    if(MSVC)
        target_compile_options(ai_monitor_demo PRIVATE /W4)
    else()
        target_compile_options(ai_monitor_demo PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    install(TARGETS ai_monitor_demo DESTINATION bin)

    # TTS demo - REMOVED (Piper TTS implementation deleted)
    # Will be replaced with JVE-based tests after integration

    # TTS Test Suite
    add_executable(tts_test
        tests/tts_test.cpp
        ${TTS_SOURCES}
        ${TTS_HEADERS}
        ${CORE_SOURCES}
        ${CORE_HEADERS}
        ${AUDIO_SOURCES}
        ${AUDIO_HEADERS}
    )

    target_include_directories(tts_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_include_directories(tts_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/external/miniaudio)
    target_link_libraries(tts_test PRIVATE nlohmann_json::nlohmann_json)
    target_compile_definitions(tts_test PRIVATE JESTER_HAS_AUDIO=1)

    # Optionally link ONNX Runtime for Piper TTS tests
    if(JESTER_BUILD_TTS AND ONNXRUNTIME_FOUND)
        target_include_directories(tts_test PRIVATE ${ONNXRUNTIME_INCLUDE_DIR})
        target_link_libraries(tts_test PRIVATE ${ONNXRUNTIME_LIB})
        target_compile_definitions(tts_test PRIVATE JESTER_HAS_ONNX=1)

        # Copy ONNX Runtime DLL to output directory on Windows
        if(WIN32 AND EXISTS "${ONNXRUNTIME_DLL}")
            add_custom_command(TARGET tts_test POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${ONNXRUNTIME_DLL}"
                    "$<TARGET_FILE_DIR:tts_test>"
                COMMENT "Copying ONNX Runtime DLL to tts_test output directory"
            )
        endif()
    endif()

    if(MSVC)
        target_compile_options(tts_test PRIVATE /W4)
    else()
        target_compile_options(tts_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    install(TARGETS tts_test DESTINATION bin)

    # Piper TTS tests - REMOVED (test files deleted)
    # These tests were for the incomplete Piper TTS implementation:
    #   - test_loadvoice
    #   - simple_tts_audio_test  
    #   - test_text_mode
    #   - test_piper_debug
    # Will be replaced with JVE-based tests after integration
endif()

# ========================================
# Unit Tests (Google Test)
# ========================================
if(JESTER_BUILD_TESTS)
    message(STATUS "")
    message(STATUS "Configuring unit tests...")

    add_executable(jester_tests
        tests/unit/test_pattern_matcher.cpp
        tests/unit/test_aircraft_module.cpp
        tests/unit/test_mode_system.cpp
        ${CONVERSATION_SOURCES}
        ${CONVERSATION_HEADERS}
        ${AIRCRAFT_SOURCES}
        ${AIRCRAFT_HEADERS}
        ${MODES_SOURCES}
        ${MODES_HEADERS}
        ${DCS_SOURCES}
        ${DCS_HEADERS}
        ${CORE_SOURCES}
        ${CORE_HEADERS}
    )

    target_include_directories(jester_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

    target_link_libraries(jester_tests PRIVATE
        gtest_main
        nlohmann_json::nlohmann_json
    )

    if(WIN32)
        target_link_libraries(jester_tests PRIVATE ws2_32)
    endif()

    if(MSVC)
        target_compile_options(jester_tests PRIVATE /W4
            /wd4100  # Unreferenced parameter (common in tests)
        )
    else()
        target_compile_options(jester_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    # Discover tests for CTest
    gtest_discover_tests(jester_tests)

    message(STATUS "  ✓ Unit tests configured")
    message(STATUS "  ✓ Test executable: jester_tests")
    message(STATUS "  ✓ Run with: ctest or ./build/bin/Release/jester_tests.exe")
endif()

# ========================================
# Download AI Models
# ========================================
if(JESTER_DOWNLOAD_MODELS)
    include(cmake/download_models.cmake)
endif()

# ========================================
# Installation & Packaging
# ========================================
include(cmake/install_config.cmake)

# ========================================
# Build Summary
# ========================================
message(STATUS "")
message(STATUS "╔════════════════════════════════════════════╗")
message(STATUS "║         Build Configuration Summary        ║")
message(STATUS "╚════════════════════════════════════════════╝")
message(STATUS "")
message(STATUS "Build type:       ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ standard:     C++${CMAKE_CXX_STANDARD}")
message(STATUS "Install prefix:   ${CMAKE_INSTALL_PREFIX}")
message(STATUS "")
message(STATUS "Features:")
message(STATUS "  • Core System:  ✓ Enabled")
message(STATUS "  • UI Layer:     ✓ Enabled (Nuklear/GDI)")
message(STATUS "  • Conversation: ✓ Enabled")
message(STATUS "  • DCS-BIOS:     ✓ Enabled")
message(STATUS "  • AI Monitor:   ✓ Enabled")

if(JESTER_BUILD_AUDIO AND MINIAUDIO_FOUND)
    message(STATUS "  • Audio:        ✓ Enabled (miniaudio)")
elseif(JESTER_BUILD_AUDIO AND RTAUDIO_FOUND)
    message(STATUS "  • Audio:        ✓ Enabled (RtAudio)")
else()
    message(STATUS "  • Audio:        ✗ Disabled")
endif()

if(JESTER_BUILD_ASR)
    message(STATUS "  • ASR:          ⊘ Planned (Whisper.cpp)")
else()
    message(STATUS "  • ASR:          ✓ Enabled (Mock)")
endif()

if(JESTER_BUILD_TTS AND ONNXRUNTIME_FOUND)
    message(STATUS "  • TTS:          ✓ Enabled (Piper/ONNX)")
elseif(JESTER_BUILD_TTS)
    message(STATUS "  • TTS:          ⊘ ONNX Runtime not found")
else()
    message(STATUS "  • TTS:          ✓ Enabled (Mock)")
endif()

if(JESTER_BUILD_TESTS)
    message(STATUS "  • Tests:        ✓ Enabled")
else()
    message(STATUS "  • Tests:        ✗ Disabled")
endif()

message(STATUS "")
message(STATUS "═══════════════════════════════════════════════")
message(STATUS "")


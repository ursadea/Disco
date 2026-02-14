# ========================================
# Jester Voice Control System
# Main CMake Configuration
# ========================================

cmake_minimum_required(VERSION 3.20)

# ========================================
# Platform Configuration (DCS World requires x64)
# ========================================
# DCS World 2.9.2+ only runs on x64 Windows
# Verify we're building for x64 after project() is called

# Set policy to allow older subproject minimum versions (CMake 4.x compatibility)
set(CMAKE_POLICY_VERSION_MINIMUM 2.8)

# Allow older minimum versions in subprojects (for nlohmann/json, PortAudio)
if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.27")
    cmake_policy(SET CMP0150 OLD)
endif()

# Enable Hot Reload for MSVC compilers if supported
if (POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

project("JesterVoiceControlSystem" 
    VERSION 1.0.0 
    DESCRIPTION "Voice Control System for DCS World"
    LANGUAGES CXX
)

# Verify x64 architecture AFTER project() call
if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "DCS World requires x64 build. "
            "Current build is x86 (32-bit). "
            "Please use 'x64 Native Tools Command Prompt' or configure with: "
            "cmake -B out/build/x64-debug -A x64 (for Visual Studio) "
            "or use vcvarsall.bat x64 before cmake (for Ninja)")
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
option(JESTER_BUILD_AUDIO "Build audio subsystem (requires PortAudio)" ON)
option(JESTER_BUILD_ASR "Build ASR subsystem (requires Whisper.cpp)" OFF)
option(JESTER_BUILD_TTS "Build TTS subsystem (requires ONNX Runtime)" OFF)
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
# ONNX Runtime Detection (for Piper TTS)
# ========================================
if(JESTER_BUILD_TTS)
    # Check if ONNX Runtime is available
    set(ONNXRUNTIME_ROOT "${CMAKE_SOURCE_DIR}/external/onnxruntime")

    if(EXISTS "${ONNXRUNTIME_ROOT}/include/onnxruntime_cxx_api.h")
        message(STATUS "ONNX Runtime found at: ${ONNXRUNTIME_ROOT}")
        set(ONNXRUNTIME_FOUND TRUE)
        set(JESTER_HAS_ONNX TRUE)

        # Set include directory
        set(ONNXRUNTIME_INCLUDE_DIR "${ONNXRUNTIME_ROOT}/include")

        # Set library path
        if(WIN32)
            set(ONNXRUNTIME_LIB "${ONNXRUNTIME_ROOT}/lib/onnxruntime.lib")
            set(ONNXRUNTIME_DLL "${ONNXRUNTIME_ROOT}/bin/onnxruntime.dll")
        else()
            set(ONNXRUNTIME_LIB "${ONNXRUNTIME_ROOT}/lib/libonnxruntime.so")
        endif()

        message(STATUS "  • ONNX Runtime: ✓ Found")
        message(STATUS "    Include: ${ONNXRUNTIME_INCLUDE_DIR}")
        message(STATUS "    Library: ${ONNXRUNTIME_LIB}")

        # Download Piper voice models if requested
        if(JESTER_DOWNLOAD_MODELS)
            include(cmake/download_piper_voices.cmake)
        endif()
    else()
        message(STATUS "  • ONNX Runtime: ✗ Not found")
        message(STATUS "    Expected at: ${ONNXRUNTIME_ROOT}")
        message(STATUS "    Download from: https://github.com/microsoft/onnxruntime/releases")
        set(ONNXRUNTIME_FOUND FALSE)
        set(JESTER_HAS_ONNX FALSE)
    endif()
else()
    set(ONNXRUNTIME_FOUND FALSE)
    set(JESTER_HAS_ONNX FALSE)
endif()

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

# Conditionally add Piper TTS engine if ONNX Runtime is available
if(JESTER_BUILD_TTS)
    list(APPEND TTS_SOURCES src/tts/piper_tts_engine.cpp)
    list(APPEND TTS_HEADERS src/tts/piper_tts_engine.h)
endif()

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

# Conditionally add ONNX Runtime for TTS if enabled
if(JESTER_BUILD_TTS AND ONNXRUNTIME_FOUND)
    target_include_directories(JesterVoiceControlSystem PRIVATE ${ONNXRUNTIME_INCLUDE_DIR})
    target_link_libraries(JesterVoiceControlSystem PRIVATE ${ONNXRUNTIME_LIB})
    target_compile_definitions(JesterVoiceControlSystem PRIVATE JESTER_HAS_ONNX=1)

    # Copy ONNX Runtime DLL to output directory on Windows
    if(WIN32 AND EXISTS "${ONNXRUNTIME_DLL}")
        add_custom_command(TARGET JesterVoiceControlSystem POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${ONNXRUNTIME_DLL}"
                "$<TARGET_FILE_DIR:JesterVoiceControlSystem>"
            COMMENT "Copying ONNX Runtime DLL to output directory"
        )
    endif()
endif()

target_include_directories(JesterVoiceControlSystem PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Link core libraries
target_link_libraries(JesterVoiceControlSystem PRIVATE nlohmann_json::nlohmann_json)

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

    # TTS demo
    add_executable(tts_demo
        tests/tts_demo.cpp
        ${TTS_SOURCES}
        ${TTS_HEADERS}
        ${CORE_SOURCES}
        ${CORE_HEADERS}
    )

    target_include_directories(tts_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(tts_demo PRIVATE nlohmann_json::nlohmann_json)

    # Optionally link audio for actual playback
    if(JESTER_BUILD_AUDIO AND MINIAUDIO_FOUND)
        target_sources(tts_demo PRIVATE ${AUDIO_SOURCES} ${AUDIO_HEADERS})
        target_include_directories(tts_demo PRIVATE ${CMAKE_SOURCE_DIR}/external/miniaudio)
        target_compile_definitions(tts_demo PRIVATE JESTER_HAS_AUDIO=1)
    endif()

    # Optionally link ONNX Runtime for Piper TTS
    if(JESTER_BUILD_TTS AND ONNXRUNTIME_FOUND)
        target_include_directories(tts_demo PRIVATE ${ONNXRUNTIME_INCLUDE_DIR})
        target_link_libraries(tts_demo PRIVATE ${ONNXRUNTIME_LIB})
        target_compile_definitions(tts_demo PRIVATE JESTER_HAS_ONNX=1)

        # Copy ONNX Runtime DLL to output directory on Windows
        if(WIN32 AND EXISTS "${ONNXRUNTIME_DLL}")
            add_custom_command(TARGET tts_demo POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${ONNXRUNTIME_DLL}"
                    "$<TARGET_FILE_DIR:tts_demo>"
                COMMENT "Copying ONNX Runtime DLL to tts_demo output directory"
            )
        endif()
    endif()

    if(MSVC)
        target_compile_options(tts_demo PRIVATE /W4)
    else()
        target_compile_options(tts_demo PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    install(TARGETS tts_demo DESTINATION bin)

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

    # LoadVoice Test
    if(JESTER_BUILD_TTS AND ONNXRUNTIME_FOUND)
        add_executable(test_loadvoice
            tests/test_loadvoice.cpp
            ${TTS_SOURCES}
            ${TTS_HEADERS}
            ${CORE_SOURCES}
            ${CORE_HEADERS}
        )

        target_include_directories(test_loadvoice PRIVATE 
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${ONNXRUNTIME_INCLUDE_DIR})
        target_link_libraries(test_loadvoice PRIVATE 
            nlohmann_json::nlohmann_json
            ${ONNXRUNTIME_LIB})
        target_compile_definitions(test_loadvoice PRIVATE JESTER_HAS_ONNX=1)

        # Copy ONNX Runtime DLL
        if(WIN32 AND EXISTS "${ONNXRUNTIME_DLL}")
            add_custom_command(TARGET test_loadvoice POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${ONNXRUNTIME_DLL}"
                    "$<TARGET_FILE_DIR:test_loadvoice>"
                COMMENT "Copying ONNX Runtime DLL to test_loadvoice output directory"
            )
        endif()

        if(MSVC)
            target_compile_options(test_loadvoice PRIVATE /W4)
        else()
            target_compile_options(test_loadvoice PRIVATE -Wall -Wextra -Wpedantic)
        endif()

        install(TARGETS test_loadvoice DESTINATION bin)

        message(STATUS "  • test_loadvoice:   ✓ Enabled")

        # Simple TTS Audio Test
        add_executable(simple_tts_audio_test
            tests/simple_tts_audio_test.cpp
            ${TTS_SOURCES}
            ${TTS_HEADERS}
            ${CORE_SOURCES}
            ${CORE_HEADERS}
            ${AUDIO_SOURCES}
            ${AUDIO_HEADERS}
        )

        target_include_directories(simple_tts_audio_test PRIVATE 
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_CURRENT_SOURCE_DIR}/external/miniaudio
            ${ONNXRUNTIME_INCLUDE_DIR})
        target_link_libraries(simple_tts_audio_test PRIVATE 
            nlohmann_json::nlohmann_json
            ${ONNXRUNTIME_LIB})
        target_compile_definitions(simple_tts_audio_test PRIVATE 
            JESTER_HAS_ONNX=1
            JESTER_HAS_AUDIO=1)

        # Copy ONNX Runtime DLL
        if(WIN32 AND EXISTS "${ONNXRUNTIME_DLL}")
            add_custom_command(TARGET simple_tts_audio_test POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${ONNXRUNTIME_DLL}"
                    "$<TARGET_FILE_DIR:simple_tts_audio_test>"
                COMMENT "Copying ONNX Runtime DLL to simple_tts_audio_test output directory"
            )
        endif()

        if(MSVC)
            target_compile_options(simple_tts_audio_test PRIVATE /W4)
        else()
            target_compile_options(simple_tts_audio_test PRIVATE -Wall -Wextra -Wpedantic)
        endif()

        install(TARGETS simple_tts_audio_test DESTINATION bin)

        message(STATUS "  • simple_tts_audio_test: ✓ Enabled")

        # Text-Mode Verification Test
        add_executable(test_text_mode
            tests/test_text_mode.cpp
            ${TTS_SOURCES}
            ${TTS_HEADERS}
            ${CORE_SOURCES}
            ${CORE_HEADERS}
        )

        target_include_directories(test_text_mode PRIVATE 
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${ONNXRUNTIME_INCLUDE_DIR})
        target_link_libraries(test_text_mode PRIVATE 
            nlohmann_json::nlohmann_json
            ${ONNXRUNTIME_LIB})
        target_compile_definitions(test_text_mode PRIVATE JESTER_HAS_ONNX=1)

        # Copy ONNX Runtime DLL
        if(WIN32 AND EXISTS "${ONNXRUNTIME_DLL}")
            add_custom_command(TARGET test_text_mode POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${ONNXRUNTIME_DLL}"
                    "$<TARGET_FILE_DIR:test_text_mode>"
                COMMENT "Copying ONNX Runtime DLL to test_text_mode output directory"
            )
        endif()

        if(MSVC)
            target_compile_options(test_text_mode PRIVATE /W4)
        else()
            target_compile_options(test_text_mode PRIVATE -Wall -Wextra -Wpedantic)
        endif()

        install(TARGETS test_text_mode DESTINATION bin)

        message(STATUS "  • test_text_mode:       ✓ Enabled")

        # Piper Debug Test (saves WAV file)
        add_executable(test_piper_debug
            tests/test_piper_debug.cpp
            ${TTS_SOURCES}
            ${TTS_HEADERS}
            ${CORE_SOURCES}
            ${CORE_HEADERS}
        )

        target_include_directories(test_piper_debug PRIVATE 
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${ONNXRUNTIME_INCLUDE_DIR})
        target_link_libraries(test_piper_debug PRIVATE 
            nlohmann_json::nlohmann_json
            ${ONNXRUNTIME_LIB})
        target_compile_definitions(test_piper_debug PRIVATE JESTER_HAS_ONNX=1)

        if(WIN32 AND EXISTS "${ONNXRUNTIME_DLL}")
            add_custom_command(TARGET test_piper_debug POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${ONNXRUNTIME_DLL}"
                    "$<TARGET_FILE_DIR:test_piper_debug>"
            )
        endif()

        install(TARGETS test_piper_debug DESTINATION bin)
    endif()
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


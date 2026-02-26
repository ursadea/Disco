# ========================================
# Disco Flight Assistant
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

project("DiscoFlightAssistant" 
    VERSION 1.0.0 
    DESCRIPTION "Disco Flight Assistant - Voice Control for DCS World"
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
        message("  Add -A x64 to your cmake command:")
        message("    cmake -B build -G \"${CMAKE_GENERATOR}\" -A x64")
        message("")
    elseif(CMAKE_GENERATOR MATCHES "Ninja")
        message("SOLUTION for Ninja generator:")
        message("  Ninja requires the x64 Native Tools environment.")
        message("")
        message("  Option 1 - Use a CMake preset (recommended):")
        message("    cmake --preset x64-release")
        message("    cmake --build out/build/x64-release")
        message("")
        message("  Option 2 - Open 'x64 Native Tools Command Prompt for VS 2026'")
        message("    then: cmake -B build -G Ninja")
        message("          cmake --build build")
        message("")
        message("  Option 3 - Build from the Visual Studio IDE (Build menu).")
        message("")
    else()
        message("SOLUTION:")
        message("  cmake --preset x64-release")
        message("  cmake --build out/build/x64-release")
        message("")
    endif()

    message(FATAL_ERROR "Build halted: x86 architecture not supported")
endif()

# Verify we got x64
if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(STATUS "x64 architecture verified ✓")
endif()

# ========================================
# Linker Architecture Safeguard (MSVC)
# ========================================
# If this build tree was previously configured from a non-x64 environment
# the cache may contain /machine:X86 in the linker flags.  Detect and correct
# that here with FORCE so the next cmake run also picks up the fix.
if(MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(_lf_corrected FALSE)
    foreach(_lf_var
            CMAKE_EXE_LINKER_FLAGS
            CMAKE_SHARED_LINKER_FLAGS
            CMAKE_MODULE_LINKER_FLAGS)
        if("${${_lf_var}}" MATCHES "/[Mm][Aa][Cc][Hh][Ii][Nn][Ee]:[Xx]86")
            string(REGEX REPLACE
                "/[Mm][Aa][Cc][Hh][Ii][Nn][Ee]:[Xx]86" "/machine:X64"
                _lf_fixed "${${_lf_var}}")
            set(${_lf_var} "${_lf_fixed}" CACHE STRING "" FORCE)
            set(_lf_corrected TRUE)
        endif()
    endforeach()
    if(_lf_corrected)
        message(STATUS "  ✓ Stale /machine:X86 linker flag corrected to /machine:X64")
    endif()
    unset(_lf_var)
    unset(_lf_fixed)
    unset(_lf_corrected)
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
option(DISCO_BUILD_TESTS "Build test executables" ON)
option(DISCO_BUILD_AUDIO "Build audio subsystem (miniaudio)" ON)
option(DISCO_BUILD_UI    "Build wxWidgets UI (requires scripts/setup_wxwidgets.ps1)" ON)
# Note: ASR and TTS will be provided by Lean JVE (Phase 1)
# option(DISCO_BUILD_ASR "Build ASR subsystem" OFF) - Removed, use JVE
# option(DISCO_BUILD_TTS "Build TTS subsystem" OFF) - Removed, use JVE
option(DISCO_DOWNLOAD_MODELS "Automatically download AI models" ON)
option(DISCO_USE_GPU "Enable GPU acceleration (CUDA/DirectML)" OFF)

# ========================================
# Include Dependency Management
# ========================================
message(STATUS "")
message(STATUS "╔════════════════════════════════════════════╗")
message(STATUS "║  Disco Flight Assistant v${PROJECT_VERSION}  ║")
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
if(DISCO_BUILD_TESTS)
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
    message(STATUS "  ⊘ Tests disabled (DISCO_BUILD_TESTS=OFF)")
endif()

# ========================================
# Voice Engine (Disco Voice Engine)
# ========================================
# Disco Voice Engine provides TTS (Text-to-Speech) and ASR (Automatic Speech Recognition)
# using Sherpa-ONNX with Piper models for TTS and Zipformer for ASR
add_subdirectory(voice_engine)
message(STATUS "Disco Voice Engine integrated: TTS + ASR available")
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

# Intent pipeline — requires UI_SOURCES (UIEvent factories); main exe only
set(PIPELINE_SOURCES
    src/conversation/PhraseResolver.cpp
    src/conversation/IntentPipeline.cpp
)
set(PIPELINE_HEADERS
    src/conversation/IntentResult.h
    src/conversation/PhraseResolver.h
    src/conversation/IntentPipeline.h
)

set(DCS_SOURCES
    src/dcs/dcs_connection.cpp
    src/dcs/dcs_state.cpp
    src/dcs/dcs_manager.cpp
    src/dcs/mock_dcs_connection.cpp
    src/dcs/control_definitions.cpp
    src/dcs/DCSBIOSInterface.cpp
)

set(DCS_HEADERS
    src/dcs/dcs_connection.h
    src/dcs/dcs_state.h
    src/dcs/dcs_manager.h
    src/dcs/mock_dcs_connection.h
    src/dcs/control_definitions.h
    src/dcs/DCSBIOSInterface.h
)

# UI sources — framework-agnostic (always compiled)
set(UI_SOURCES
    src/ui/ui_event_queue.cpp
    src/ui/disco_ui_state.cpp
)

# UI headers — listed for IDE discovery; wx-specific ones require wxWidgets
set(UI_HEADERS
    src/ui/ui_event_queue.h
    src/ui/disco_ui_state.h
    src/ui/UIEvents.h
    src/ui/disco_theme.h
    src/ui/DiscoApp.h
    src/ui/MainFrame.h
    src/ui/DiscoConnectionPanel.h
    src/ui/DiscoModePanel.h
    src/ui/DiscoSoundPanel.h
    src/ui/MonitorPanel.h
    src/ui/ChecklistPanel.h
    src/ui/ConfigPanel.h
    src/ui/DebugPanel.h
)

# UI wxWidgets-specific sources (compiled only when DISCO_WX_FOUND)
set(UI_WX_SOURCES
    src/ui/DiscoApp.cpp
    src/ui/MainFrame.cpp
    src/ui/DiscoConnectionPanel.cpp
    src/ui/DiscoModePanel.cpp
    src/ui/DiscoSoundPanel.cpp
    src/ui/MonitorPanel.cpp
    src/ui/ChecklistPanel.cpp
    src/ui/ConfigPanel.cpp
    src/ui/DebugPanel.cpp
)

set(AUDIO_SOURCES
    src/audio/miniaudio_impl.cpp       # MUST be first - compiles miniaudio
    src/audio/audio_device_manager.cpp
    src/audio/audio_input.cpp
    src/audio/audio_output.cpp
    src/audio/audio_manager.cpp
    src/audio/voice_manager.cpp        # Phase 1: Voice integration
)

set(AUDIO_HEADERS
    src/audio/audio_device_manager.h
    src/audio/audio_input.h
    src/audio/audio_output.h
    src/audio/audio_manager.h
    src/audio/voice_manager.h          # Phase 1: Voice integration
)

set(UTIL_HEADERS
    src/util/thread_safe_queue.h      # Phase 1: Thread-safe queue for audio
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

# Legacy sequencing — old callback-based architecture; used ONLY by sequence_checklist_test
set(SEQUENCE_LEGACY_SOURCES
    src/sequences/sequence.cpp
    src/sequences/sequence_runner.cpp
    src/sequences/checklist.cpp
    src/sequences/checklist_manager.cpp
)
set(SEQUENCE_LEGACY_HEADERS
    src/sequences/sequence.h
    src/sequences/sequence_runner.h
    src/sequences/checklist.h
    src/sequences/checklist_manager.h
)

# New sequencing architecture — DCS-BIOS-aware; used by the main executable
set(SEQUENCING_SOURCES
    src/sequencing/SequenceDefinition.cpp
    src/sequencing/ChecklistDefinition.cpp
    src/sequencing/SequenceRunner.cpp
    src/sequencing/ChecklistManager.cpp
)
set(SEQUENCING_HEADERS
    src/sequencing/SequenceDefinition.h
    src/sequencing/ChecklistDefinition.h
    src/sequencing/SequenceRunner.h
    src/sequencing/ChecklistManager.h
)

# Keep SEQUENCE_SOURCES pointing at legacy for any remaining references
set(SEQUENCE_SOURCES  ${SEQUENCE_LEGACY_SOURCES})
set(SEQUENCE_HEADERS  ${SEQUENCE_LEGACY_HEADERS})

# Piper TTS engine removed - will be replaced by Lean JVE
# Mock TTS engine remains for testing

# ========================================
# Main Executable
# ========================================
add_executable(DiscoFlightAssistant 
    "DiscoFlightAssistant.cpp" 
    "DiscoFlightAssistant.h"
    ${CORE_SOURCES}
    ${CORE_HEADERS}
    ${CONVERSATION_SOURCES}
    ${CONVERSATION_HEADERS}
    ${PIPELINE_SOURCES}
    ${PIPELINE_HEADERS}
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
    ${SEQUENCING_SOURCES}
    ${SEQUENCING_HEADERS}
    ${UTIL_HEADERS}
)

target_compile_definitions(DiscoFlightAssistant PRIVATE DISCO_HAS_DCS=1)

# Conditionally add audio sources if enabled
if(DISCO_BUILD_AUDIO AND MINIAUDIO_FOUND)
    target_sources(DiscoFlightAssistant PRIVATE
        ${AUDIO_SOURCES}
        ${AUDIO_HEADERS}
    )
    target_compile_definitions(DiscoFlightAssistant PRIVATE DISCO_HAS_AUDIO=1)

    # Add miniaudio and voice_engine include directories
    target_include_directories(DiscoFlightAssistant PRIVATE 
        ${CMAKE_SOURCE_DIR}/external/miniaudio
        ${CMAKE_CURRENT_SOURCE_DIR}/voice_engine/include)
endif()

# ONNX Runtime removed - will be provided by Disco Voice Engine
# Voice Engine will handle model loading and inference

target_include_directories(DiscoFlightAssistant PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Link core libraries
target_link_libraries(DiscoFlightAssistant PRIVATE 
    nlohmann_json::nlohmann_json
    disco_voice_engine  # Disco Voice Engine: TTS + ASR
)

# No audio library linking needed - miniaudio is header-only!

# ── wxWidgets (Phase 4 UI) ───────────────────────────────────────────────────
# Linked per-target so only DiscoFlightAssistant gets the wxWidgets headers and
# link flags; test executables are unaffected.
if(DISCO_BUILD_UI AND DISCO_WX_FOUND)
    # ── wx-dependent source files (Sections 2-5) ──────────────────────────
    target_sources(DiscoFlightAssistant PRIVATE
        ${UI_WX_SOURCES}
    )

    # ── Include paths + compile definitions ─────────────────────────────
    target_include_directories(DiscoFlightAssistant PRIVATE
        ${wxWidgets_INCLUDE_DIRS})
    target_compile_definitions(DiscoFlightAssistant PRIVATE
        ${wxWidgets_DEFINITIONS}
        $<$<CONFIG:Debug>:${wxWidgets_DEFINITIONS_DEBUG}>)

    # ── Link libraries ───────────────────────────────────────────────
    target_link_libraries(DiscoFlightAssistant PRIVATE
        ${wxWidgets_LIBRARIES}
        comctl32 rpcrt4 oleaut32 uuid)

    # ── Linker subsystem ───────────────────────────────────────────────────────
    # wxWidgets always provides WinMain(), not main(), so /SUBSYSTEM:WINDOWS is
    # required for ALL build types — the CRT startup must call WinMainCRTStartup.
    # Using /SUBSYSTEM:CONSOLE would require main() which wxWidgets does not
    # supply and would cause LNK2019 at link time.
    #
    # Debug builds are debuggable via the VS debugger and its Output window
    # without needing a separate console; log files in bin/logs/ are also
    # available.  This matches the user requirement of debug builds behaving
    # "similarly to release builds, only producing debug artifacts".
    set_target_properties(DiscoFlightAssistant PROPERTIES WIN32_EXECUTABLE TRUE)
else()
    # wxWidgets not available — compile the legacy console entry point so the
    # project still links and runs while setup_wxwidgets.ps1 hasn't been run.
    target_compile_definitions(DiscoFlightAssistant PRIVATE DISCO_NO_WX=1)
endif()

# ── Windows system libraries ─────────────────────────────────────────────────
if(WIN32)
    # user32  — basic Win32 (always needed)
    # ws2_32  — Winsock, used by DCS-BIOS UDP
    # winmm   — multimedia timers (miniaudio) ← only when audio is enabled
    # ole32   — COM (miniaudio + wxWidgets both need this)
    target_link_libraries(DiscoFlightAssistant PRIVATE user32 ws2_32)
    if(DISCO_BUILD_AUDIO AND MINIAUDIO_FOUND)
        target_link_libraries(DiscoFlightAssistant PRIVATE winmm ole32)
    elseif(DISCO_BUILD_UI AND DISCO_WX_FOUND)
        # wxWidgets also needs ole32 when audio is not enabled
        target_link_libraries(DiscoFlightAssistant PRIVATE ole32)
    endif()
endif()

# Compiler warnings
if(MSVC)
    target_compile_options(DiscoFlightAssistant PRIVATE
        /W4
        /wd4996  # Disable 'unsafe' function warnings (localtime, vsprintf, fopen)
        /wd4100  # Disable unreferenced parameter warnings
        /wd4101  # Disable unreferenced local variable warnings
    )
else()
    target_compile_options(DiscoFlightAssistant PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Install
install(TARGETS DiscoFlightAssistant DESTINATION bin)
install(DIRECTORY data/ DESTINATION data)

# ── Post-build: mirror data/ next to the exe so it runs from any directory ──
add_custom_command(TARGET DiscoFlightAssistant POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/data"
        "$<TARGET_FILE_DIR:DiscoFlightAssistant>/data"
    COMMENT "Syncing data/ → build output")

add_custom_command(TARGET DiscoFlightAssistant POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:DiscoFlightAssistant>/logs"
    COMMENT "Creating logs/ in build output")

# ── Post-build: copy Sherpa-ONNX DLLs next to the exe ───────────────────────
# voice_engine is a static lib — its POST_BUILD copies go to lib/, not bin/.
# We do the exe-side copy here so the runtime loader can find them.
file(GLOB SHERPA_RUNTIME_DLLS
    "${CMAKE_SOURCE_DIR}/voice_engine/external/sherpa-onnx/lib/*.dll")
foreach(dll IN LISTS SHERPA_RUNTIME_DLLS)
    add_custom_command(TARGET DiscoFlightAssistant POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${dll}" "$<TARGET_FILE_DIR:DiscoFlightAssistant>"
        COMMENT "Copying Sherpa DLL: ${dll}")
endforeach()

if(EXISTS "${CMAKE_SOURCE_DIR}/voice_engine/external/espeak-ng/libespeak-ng.dll")
    add_custom_command(TARGET DiscoFlightAssistant POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/voice_engine/external/espeak-ng/libespeak-ng.dll"
            "$<TARGET_FILE_DIR:DiscoFlightAssistant>"
        COMMENT "Copying libespeak-ng.dll")
endif()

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

    # ui_demo removed — Nuklear Win32 demo replaced by wxWidgets

    # Audio demo
    if(DISCO_BUILD_AUDIO AND MINIAUDIO_FOUND)
        add_executable(audio_demo
            tests/audio_demo.cpp
            ${AUDIO_SOURCES}
            ${AUDIO_HEADERS}
            ${CONVERSATION_SOURCES}
            ${CONVERSATION_HEADERS}
            ${CORE_SOURCES}
            ${CORE_HEADERS}
            ${UI_SOURCES}
        )

        target_include_directories(audio_demo PRIVATE 
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_SOURCE_DIR}/external/miniaudio
            ${CMAKE_CURRENT_SOURCE_DIR}/voice_engine/include)
        target_link_libraries(audio_demo PRIVATE nlohmann_json::nlohmann_json disco_voice_engine)
        target_compile_definitions(audio_demo PRIVATE DISCO_HAS_AUDIO=1)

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
            ${CONVERSATION_SOURCES}
            ${CONVERSATION_HEADERS}
            ${CORE_SOURCES}
            ${CORE_HEADERS}
            ${UI_SOURCES}
        )

        target_include_directories(test_miniaudio PRIVATE 
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_SOURCE_DIR}/external/miniaudio
            ${CMAKE_CURRENT_SOURCE_DIR}/voice_engine/include)
        target_link_libraries(test_miniaudio PRIVATE nlohmann_json::nlohmann_json disco_voice_engine)
        target_compile_definitions(test_miniaudio PRIVATE DISCO_HAS_AUDIO=1)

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

    # Voice Integration Demo - Phase 1 Complete Test
    if(DISCO_BUILD_AUDIO AND MINIAUDIO_FOUND)
        add_executable(voice_integration_demo
            tests/voice_integration_demo.cpp
            ${AUDIO_SOURCES}
            ${AUDIO_HEADERS}
            ${CONVERSATION_SOURCES}
            ${CONVERSATION_HEADERS}
            ${CORE_SOURCES}
            ${CORE_HEADERS}
            ${UI_SOURCES}
        )

        target_include_directories(voice_integration_demo PRIVATE 
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_SOURCE_DIR}/external/miniaudio
            ${CMAKE_CURRENT_SOURCE_DIR}/voice_engine/include)
        target_link_libraries(voice_integration_demo PRIVATE nlohmann_json::nlohmann_json disco_voice_engine winmm ole32)
        target_compile_definitions(voice_integration_demo PRIVATE DISCO_HAS_AUDIO=1)

        if(MSVC)
            target_compile_options(voice_integration_demo PRIVATE /W4)
        else()
            target_compile_options(voice_integration_demo PRIVATE -Wall -Wextra -Wpedantic)
        endif()

        install(TARGETS voice_integration_demo DESTINATION bin)

        message(STATUS "  • voice_integration_demo: ✓ Enabled")
    endif()

    # Sequence & Checklist Test - Phase 3 Verification
    add_executable(sequence_checklist_test
        tests/sequence_checklist_test.cpp
        ${SEQUENCE_LEGACY_SOURCES}
        ${SEQUENCE_LEGACY_HEADERS}
        ${CORE_SOURCES}
        ${CORE_HEADERS}
    )

    target_include_directories(sequence_checklist_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(sequence_checklist_test PRIVATE nlohmann_json::nlohmann_json)

    if(MSVC)
        target_compile_options(sequence_checklist_test PRIVATE /W4)
    else()
        target_compile_options(sequence_checklist_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    install(TARGETS sequence_checklist_test DESTINATION bin)

    message(STATUS "  • sequence_checklist_test: ✓ Enabled")

    # ui_architecture_test removed — Nuklear Phase 4 test; wxWidgets tests to be added

    # TTS demo - REMOVED (Piper TTS implementation deleted)
    # Will be replaced with JVE-based tests after integration

    # TTS Test Suite
    add_executable(tts_test
        tests/tts_test.cpp
        ${TTS_SOURCES}
        ${TTS_HEADERS}
        ${CORE_SOURCES}
        ${CORE_HEADERS}
        ${CONVERSATION_SOURCES}
        ${CONVERSATION_HEADERS}
        ${AUDIO_SOURCES}
        ${AUDIO_HEADERS}
        ${UI_SOURCES}
    )

    target_include_directories(tts_test PRIVATE 
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/external/miniaudio
        ${CMAKE_CURRENT_SOURCE_DIR}/voice_engine/include)
    target_link_libraries(tts_test PRIVATE nlohmann_json::nlohmann_json disco_voice_engine)
    target_compile_definitions(tts_test PRIVATE DISCO_HAS_AUDIO=1)

    # Optionally link ONNX Runtime for Piper TTS tests
    if(DISCO_BUILD_TTS AND ONNXRUNTIME_FOUND)
        target_include_directories(tts_test PRIVATE ${ONNXRUNTIME_INCLUDE_DIR})
        target_link_libraries(tts_test PRIVATE ${ONNXRUNTIME_LIB})
        target_compile_definitions(tts_test PRIVATE DISCO_HAS_ONNX=1)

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
if(DISCO_BUILD_TESTS)
    message(STATUS "")
    message(STATUS "Configuring unit tests...")

    add_executable(disco_tests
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

    target_include_directories(disco_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

    target_link_libraries(disco_tests PRIVATE
        gtest_main
        nlohmann_json::nlohmann_json
    )

    if(WIN32)
        target_link_libraries(disco_tests PRIVATE ws2_32)
    endif()

    if(MSVC)
        target_compile_options(disco_tests PRIVATE /W4
            /wd4100  # Unreferenced parameter (common in tests)
        )
    else()
        target_compile_options(disco_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    # Discover tests for CTest
    gtest_discover_tests(disco_tests)

    message(STATUS "  ✓ Unit tests configured")
    message(STATUS "  ✓ Test executable: disco_tests")
    message(STATUS "  ✓ Run with: ctest or ./build/bin/Release/disco_tests.exe")
endif()

# ========================================
# Download AI Models
# ========================================
if(DISCO_DOWNLOAD_MODELS)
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
if(DISCO_BUILD_UI AND DISCO_WX_FOUND)
    message(STATUS "  • UI Layer:     ✓ Ready (wxWidgets — awaiting Phase 4 panels)")
elseif(DISCO_BUILD_UI)
    message(STATUS "  • UI Layer:     ⊘ Pending — run: .\\scripts\\setup_wxwidgets.ps1")
else()
    message(STATUS "  • UI Layer:     ✗ Disabled (DISCO_BUILD_UI=OFF)")
endif()
message(STATUS "  • Conversation: ✓ Enabled")
message(STATUS "  • DCS-BIOS:     ✓ Enabled")
message(STATUS "  • AI Monitor:   ✓ Enabled")

if(DISCO_BUILD_AUDIO AND MINIAUDIO_FOUND)
    message(STATUS "  • Audio:        ✓ Enabled (miniaudio)")
elseif(DISCO_BUILD_AUDIO AND RTAUDIO_FOUND)
    message(STATUS "  • Audio:        ✓ Enabled (RtAudio)")
else()
    message(STATUS "  • Audio:        ✗ Disabled")
endif()

if(DISCO_BUILD_ASR)
    message(STATUS "  • ASR:          ⊘ Planned (Whisper.cpp)")
else()
    message(STATUS "  • ASR:          ✓ Enabled (Mock)")
endif()

if(DISCO_BUILD_TTS AND ONNXRUNTIME_FOUND)
    message(STATUS "  • TTS:          ✓ Enabled (Piper/ONNX)")
elseif(DISCO_BUILD_TTS)
    message(STATUS "  • TTS:          ⊘ ONNX Runtime not found")
else()
    message(STATUS "  • TTS:          ✓ Enabled (Mock)")
endif()

if(DISCO_BUILD_TESTS)
    message(STATUS "  • Tests:        ✓ Enabled")
else()
    message(STATUS "  • Tests:        ✗ Disabled")
endif()

message(STATUS "")
message(STATUS "═══════════════════════════════════════════════")
message(STATUS "")


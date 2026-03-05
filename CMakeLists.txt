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

# ========================================
# Generator Selection
# ========================================
# For Visual Studio IDE integration, use the Visual Studio generator
# For command-line builds, use Ninja (but ensure x64 environment)
if(NOT CMAKE_GENERATOR)
    # Auto-select based on platform
    if(MSVC_IDE)
        # Inside Visual Studio IDE — CMAKE_GENERATOR will already be set
        message(STATUS "Building with Visual Studio IDE generator")
    elseif(WIN32 AND NOT DEFINED ENV{VCToolsRedistDir})
        # Windows but no VS environment — use a default
        message(STATUS "No CMAKE_GENERATOR specified; using Visual Studio for IDE integration")
        message(STATUS "Tip: For command-line builds, use:")
        message(STATUS "  cmake -B build -G \"Visual Studio 18 2025\" -A x64")
        message(STATUS "  cmake --build build --config Release")
    endif()
endif()

# Set default build type for single-config generators (Ninja, Makefiles, etc.)
# Multi-config generators (Visual Studio) ignore CMAKE_BUILD_TYPE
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
# MSVC Runtime Library Configuration
# ========================================
# Explicitly set runtime library to dynamic CRT (/MD for Release, /MDd for Debug)
# This ensures the linker properly includes the CRT import libraries.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
    # Also set the older flag for compatibility
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /MD")
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} /MDd")
endif()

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
option(DISCO_BUILD_LEGACY_DEMOS "Build legacy demonstration programs (uses old src/sequences API)" OFF)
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
# Feature Libraries (Phase B Refactoring)
# ========================================
# Split disco_core into feature-specific libraries for better dependency management:
#   - disco_core_base:  Core infrastructure (logging, config, events)
#   - disco_core_dcs:   DCS integration (requires ws2_32)
#   - disco_core_voice: Audio/Voice features (requires disco_voice_engine)
#   - disco_core_ui:    UI layer (requires wxWidgets)
#   - disco_core:       Unified library linking all features (backward compatibility)
include(cmake/feature_libraries.cmake)

# ========================================
# Main Executable
# ========================================
add_executable(DiscoFlightAssistant 
    "DiscoFlightAssistant.cpp" 
    "DiscoFlightAssistant.h"
)

target_include_directories(DiscoFlightAssistant PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Link the unified disco_core library (which includes all feature libraries)
target_link_libraries(DiscoFlightAssistant PRIVATE disco_core)

# All dependencies (nlohmann_json, ws2_32, disco_voice_engine, wxWidgets)
# are now transitively available via disco_core PUBLIC linkage

# Set WIN32_EXECUTABLE if wxWidgets is enabled (requires WinMain entry point)
if(DISCO_BUILD_UI AND DISCO_WX_FOUND)
    set_target_properties(DiscoFlightAssistant PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

if(MSVC)
    # Explicitly add the MSVC runtime import libraries to ensure the linker
    # resolves compiler/CRT helper symbols when mixing static libs built with
    # different toolsets.  Use generator-expressions to pick the debug vs release
    # import libs for the active configuration.
    target_link_libraries(DiscoFlightAssistant PRIVATE
        $<$<CONFIG:Debug>:vcruntimed.lib;ucrtd.lib>
        $<$<CONFIG:Release>:vcruntime.lib;ucrt.lib>
    )
endif()

# No audio library linking needed - miniaudio is header-only!

# ── Windows system libraries ─────────────────────────────────────────────────
if(WIN32)
    # user32  — basic Win32 (always needed)
    # ws2_32  — now transitive from disco_core_dcs
    # winmm   — multimedia timers (miniaudio) ← only when audio is enabled
    # ole32   — COM (miniaudio + wxWidgets both need this)
    target_link_libraries(DiscoFlightAssistant PRIVATE user32)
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
    )
    target_include_directories(conversation_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(conversation_demo PRIVATE disco_core)

    if(MSVC)
        target_compile_options(conversation_demo PRIVATE /W4)
    else()
        target_compile_options(conversation_demo PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    install(TARGETS conversation_demo DESTINATION bin)

    # Modes demo
    add_executable(modes_demo
        tests/modes_demo.cpp
    )
    target_include_directories(modes_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(modes_demo PRIVATE disco_core)

    if(MSVC)
        target_compile_options(modes_demo PRIVATE /W4)
    else()
        target_compile_options(modes_demo PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    install(TARGETS modes_demo DESTINATION bin)

    # Aircraft module test (with live DCS connection)
    add_executable(aircraft_test
        tests/aircraft_test.cpp
    )
    target_include_directories(aircraft_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(aircraft_test PRIVATE disco_core)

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
    )
    target_include_directories(dcs_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(dcs_demo PRIVATE disco_core)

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
        )
        target_include_directories(audio_demo PRIVATE 
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_SOURCE_DIR}/external/miniaudio
            ${CMAKE_CURRENT_SOURCE_DIR}/voice_engine/include)
        target_link_libraries(audio_demo PRIVATE disco_core)
        target_compile_definitions(audio_demo PRIVATE DISCO_HAS_AUDIO=1)

        if(MSVC)
            target_compile_options(audio_demo PRIVATE /W4)
        else()
            target_compile_options(audio_demo PRIVATE -Wall -Wextra -Wpedantic)
        endif()

        install(TARGETS audio_demo DESTINATION bin)

        message(STATUS "  • audio_demo:       ✓ Enabled")
        message(STATUS "  • test_miniaudio:   ⊘ Removed (covered by audio_demo)")
    else()
        message(STATUS "Skipping audio demos (audio subsystem not enabled)")
    endif()

    # ASR demo - LEGACY (uses archived asr_manager)
    if(DISCO_BUILD_LEGACY_DEMOS)
        add_executable(asr_demo
            tests/asr_demo.cpp
        )
        target_include_directories(asr_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(asr_demo PRIVATE disco_core)

        if(MSVC)
            target_compile_options(asr_demo PRIVATE /W4)
        else()
            target_compile_options(asr_demo PRIVATE -Wall -Wextra -Wpedantic)
        endif()

        install(TARGETS asr_demo DESTINATION bin)
        message(STATUS "  • asr_demo: ✓ Enabled (LEGACY)")
    else()
        message(STATUS "  • asr_demo: ⊘ Disabled (uses legacy asr_manager, set DISCO_BUILD_LEGACY_DEMOS=ON)")
    endif()

    # AI Monitor demo

    add_executable(ai_monitor_demo
        tests/ai_monitor_demo.cpp
    )
    target_include_directories(ai_monitor_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(ai_monitor_demo PRIVATE disco_core)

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
        )
        target_include_directories(voice_integration_demo PRIVATE 
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_SOURCE_DIR}/external/miniaudio
            ${CMAKE_CURRENT_SOURCE_DIR}/voice_engine/include)
        target_link_libraries(voice_integration_demo PRIVATE disco_core winmm ole32)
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
    # LEGACY: Uses old src/sequences API - gated behind DISCO_BUILD_LEGACY_DEMOS
    if(DISCO_BUILD_LEGACY_DEMOS)
        add_executable(sequence_checklist_test
            tests/sequence_checklist_test.cpp
        )
        target_include_directories(sequence_checklist_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(sequence_checklist_test PRIVATE disco_core)

        if(MSVC)
            target_compile_options(sequence_checklist_test PRIVATE /W4)
        else()
            target_compile_options(sequence_checklist_test PRIVATE -Wall -Wextra -Wpedantic)
        endif()

        install(TARGETS sequence_checklist_test DESTINATION bin)

        message(STATUS "  • sequence_checklist_test: ✓ Enabled (LEGACY)")
    else()
        message(STATUS "  • sequence_checklist_test: ⊘ Disabled (set DISCO_BUILD_LEGACY_DEMOS=ON to enable)")
    endif()

    # ui_architecture_test removed — Nuklear Phase 4 test; wxWidgets tests to be added

    # Legacy Piper/ONNX TTS tests removed.
    # Current end-to-end TTS/ASR coverage lives under voice_engine/tests.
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
        tests/unit/test_thread_safe_queue.cpp
        tests/unit/test_ui_event_queue.cpp
        tests/unit/test_checklist_definition.cpp
        tests/unit/test_checklist_library.cpp
        tests/unit/test_checklist_manager.cpp
        tests/unit/test_naming_alignment.cpp
    )
    target_include_directories(disco_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(disco_tests PRIVATE disco_core gtest_main)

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

    # Integration tests for core modes
    add_executable(disco_integration_tests
        tests/integration/test_mode1_direct_control.cpp
        tests/integration/test_mode2_sequences.cpp
        tests/integration/test_mode7_checklists.cpp
        tests/integration/test_information_mode.cpp
    )
    target_include_directories(disco_integration_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(disco_integration_tests PRIVATE disco_core gtest_main)

    if(MSVC)
        target_compile_options(disco_integration_tests PRIVATE /W4 /wd4100)
    else()
        target_compile_options(disco_integration_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    gtest_discover_tests(disco_integration_tests)

    message(STATUS "  ✓ Integration tests configured")
    message(STATUS "  ✓ Test executable: disco_integration_tests")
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
else()
    message(STATUS "  • Audio:        ✗ Disabled")
endif()

if(DISCO_BUILD_AUDIO AND MINIAUDIO_FOUND)
    message(STATUS "  • Voice Engine: ✓ Enabled (Sherpa-ONNX: TTS + ASR)")
else()
    message(STATUS "  • Voice Engine: ⊘ Disabled (requires DISCO_BUILD_AUDIO=ON)")
endif()

if(DISCO_BUILD_TESTS)
    message(STATUS "  • Tests:        ✓ Enabled")
else()
    message(STATUS "  • Tests:        ✗ Disabled")
endif()

message(STATUS "")
message(STATUS "═══════════════════════════════════════════════")
message(STATUS "")


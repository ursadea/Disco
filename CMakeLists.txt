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
if (POLICY CMP0141 AND MSVC)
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

# Export compile_commands.json for LSP/editors (requires CMAKE_EXPORT_COMPILE_COMMANDS)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ========================================
# MSVC Runtime Library Configuration
# ========================================
# Explicitly set runtime library to dynamic CRT (/MD for Release, /MDd for Debug)
# This ensures the linker properly includes the CRT import libraries.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
endif()

# ========================================
# x64 Architecture Verification
# ========================================
# MUST be after project() call when CMAKE_SIZEOF_VOID_P is available
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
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
    elseif(WIN32 AND CMAKE_GENERATOR MATCHES "Ninja")
        message("SOLUTION for Windows Ninja generator:")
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
        message("  Use a 64-bit compiler and toolchain.")
        message("  Example: cmake --preset linux-release")
        message("           cmake --build out/build/linux-release")
        message("")
    endif()

    message(FATAL_ERROR "Build halted: x86 architecture not supported")
endif()

# Verify we got x64
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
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
option(DISCO_BUILD_TESTS "Build test executables" OFF)
option(DISCO_RUN_TESTS_ON_BUILD "Run all CTest tests as part of full build" OFF)
if(WIN32)
    option(DISCO_BUILD_AUDIO "Build audio subsystem (miniaudio)" ON)
    option(DISCO_BUILD_INSTALLER "Build the installer and uninstaller" ON)
else()
    option(DISCO_BUILD_AUDIO "Build audio subsystem (miniaudio)" OFF)
    option(DISCO_BUILD_INSTALLER "Build the installer and uninstaller" OFF)
endif()
option(DISCO_BUILD_UI    "Build wxWidgets UI (Windows: scripts/setup_wxwidgets.ps1; Linux: system wxGTK)" ON)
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
    if(WIN32)
        set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    endif()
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
# Disco-IO (DCS-BIOS replacement library)
# Must come after Google Test so DISCO_BUILD_IO_TESTS can link gtest_main.
# ========================================
option(DISCO_BUILD_IO "Build the disco-io DCS-BIOS replacement library" ON)
if(DISCO_BUILD_IO)
    add_subdirectory(disco-io)
    message(STATUS "Disco-IO library configured")
endif()

# ========================================
# Voice Engine (Disco Voice Engine)
# ========================================
# Disco Voice Engine provides TTS (Text-to-Speech) and ASR (Automatic Speech Recognition)
# using Sherpa-ONNX with Piper models for TTS and Zipformer for ASR
if(DISCO_BUILD_AUDIO)
    add_subdirectory(voice_engine)
    message(STATUS "Disco Voice Engine integrated: TTS + ASR available")
else()
    message(STATUS "  ⊘ Voice engine disabled (DISCO_BUILD_AUDIO=OFF)")
endif()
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

# Link the UI library, which transitively pulls in the unified disco_core library.
target_link_libraries(DiscoFlightAssistant PRIVATE disco_core_ui)

# All dependencies (nlohmann_json, ws2_32, disco_voice_engine, wxWidgets)
# are now transitively available via disco_core PUBLIC linkage

# Set WIN32_EXECUTABLE if wxWidgets is enabled (requires WinMain entry point)
if(WIN32 AND DISCO_BUILD_UI AND DISCO_WX_FOUND)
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

# ── Post-build: copy Sherpa-ONNX DLLs next to the exe (Windows only) ───────
# voice_engine is a static lib — its POST_BUILD copies go to lib/, not bin/.
# We do the exe-side copy here so the runtime loader can find them.
if(WIN32)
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
endif()

# ── Post-build: copy disco-io aircraft JSON (required for cockpit command dispatch) ──
# DiscoIO::init() looks for <exe_dir>/data/<aircraft>.json at runtime.
# The file lives in disco-io/data/ (not the root data/ tree), so it must be
# copied explicitly — the installer staging already does this; here we mirror
# that rule so dev builds work without a full install.
add_custom_command(TARGET DiscoFlightAssistant POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:DiscoFlightAssistant>/data"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/disco-io/data/F-4E.json"
        "$<TARGET_FILE_DIR:DiscoFlightAssistant>/data/F-4E.json"
    COMMENT "Copying F-4E.json next to DiscoFlightAssistant"
    VERBATIM)

# ── Post-build: copy TTS espeak-ng-data (required for phonemization) ────────
# The Piper TTS model requires Sherpa's bundled espeak-ng-data for text-to-phoneme
set(TTS_MODEL_DIR "voice_engine/models/tts/vits-piper-en_US-joe-medium")
if(EXISTS "${CMAKE_SOURCE_DIR}/${TTS_MODEL_DIR}/espeak-ng-data")
    add_custom_command(TARGET DiscoFlightAssistant POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/${TTS_MODEL_DIR}/espeak-ng-data"
            "$<TARGET_FILE_DIR:DiscoFlightAssistant>/espeak-ng-data"
        COMMENT "Copying TTS espeak-ng-data (required for phonemization)")
endif()

# ── Post-build: copy wxWidgets runtime DLLs next to the exe ───────────────────
# Required for both the application and the installer/uninstaller payload.
if(WIN32 AND DISCO_BUILD_UI AND DISCO_WX_FOUND)
    # Use wxWidgets_LIB_DIR set by cmake/wxwidgets.cmake
    foreach(_wx_dll IN ITEMS
            "wxbase32u${CMAKE_DEBUG_POSTFIX}_vc14x_x64.dll"
            "wxmsw32u${CMAKE_DEBUG_POSTFIX}_core_vc14x_x64.dll"
            "wxmsw32u${CMAKE_DEBUG_POSTFIX}_adv_vc14x_x64.dll")
        add_custom_command(TARGET DiscoFlightAssistant POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${wxWidgets_LIB_DIR}/${_wx_dll}"
                "$<TARGET_FILE_DIR:DiscoFlightAssistant>"
            COMMENT "Copying ${_wx_dll} to bin/"
            VERBATIM)
    endforeach()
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
        tests/unit/test_sequence_definition.cpp
        tests/unit/test_phrase_resolver.cpp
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
    gtest_discover_tests(disco_tests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

    message(STATUS "  ✓ Unit tests configured")
    message(STATUS "  ✓ Test executable: disco_tests")
    message(STATUS "  ✓ Run with: ctest or ./build/bin/Release/disco_tests.exe")

    # Integration tests for core modes
    add_executable(disco_integration_tests
        tests/integration/test_mode1_direct_control.cpp
        tests/integration/test_mode2_sequences.cpp
        tests/integration/test_mode5_wso_control.cpp
        tests/integration/test_mode6_wso_task_automation.cpp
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

    gtest_discover_tests(disco_integration_tests
        WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})

    message(STATUS "  ✓ Integration tests configured")
    message(STATUS "  ✓ Test executable: disco_integration_tests")

# Create test execution target when both DISCO_BUILD_TESTS and DISCO_RUN_TESTS_ON_BUILD are ON
if(DISCO_RUN_TESTS_ON_BUILD)
    add_custom_target(disco_run_all_tests
        COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure -C $<CONFIG>
        DEPENDS disco_tests disco_integration_tests
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        COMMENT "Running all Disco CTest tests as part of full build")
    message(STATUS "  ✓ Full-build test execution enabled (DISCO_RUN_TESTS_ON_BUILD=ON)")
else()
    message(STATUS "  ⊘ Full-build test execution disabled (DISCO_RUN_TESTS_ON_BUILD=OFF)")
endif()


endif() # ========================================
# Download AI Models
# ========================================
if(DISCO_DOWNLOAD_MODELS AND DISCO_BUILD_AUDIO)
    include(cmake/download_models.cmake)
    include(cmake/download_asr_models.cmake)
    include(cmake/download_piper_voices.cmake)
endif()


# ========================================
# Build Contract Verification Target
# ========================================
# This target verifies that required build artifacts and dependencies are present.
# It runs before the main application to ensure prerequisites are met.
add_custom_target(disco_verify_build_contract
    COMMENT "Verifying build contract requirements..."
)

# ========================================
# Full Build Meta-Target
# ========================================
# Explicit aggregate target for IDE/CI usage.
# Includes app + installer + tests + contract verification.
add_custom_target(disco_full_build
    COMMENT "Building full Disco stack (app + installer + tests + contract checks)")

add_dependencies(disco_full_build
    DiscoFlightAssistant
    disco_verify_build_contract)

if(DISCO_BUILD_TESTS)
    add_dependencies(disco_full_build
        disco_tests
        disco_integration_tests)
    if(DISCO_RUN_TESTS_ON_BUILD)
        add_dependencies(disco_full_build disco_run_all_tests)
    endif()
endif()

# ========================================
# Installer & Uninstaller
# ========================================
# Build the installer/uninstaller as part of the main project
# This ensures "Build All" includes the installer, and "Clean All" cleans it
if(DISCO_BUILD_INSTALLER)
    message(STATUS "")
    message(STATUS "══════════════════════════════════════════")
    message(STATUS "  Configuring Installer & Uninstaller")
    message(STATUS "══════════════════════════════════════════")

    add_subdirectory(DiscoInstaller)

    # Installer targets now exist — safe to add dependencies
    add_dependencies(disco_verify_build_contract DiscoInstaller DiscoUninstaller)
    add_dependencies(disco_full_build
        DiscoInstaller
        DiscoUninstaller
        disco_installer_verify_contract)

    message(STATUS "  ✓ DiscoInstaller configured")
    message(STATUS "  ✓ DiscoUninstaller configured")
    message(STATUS "")
else()
    message(STATUS "  ⊘ Installer disabled (DISCO_BUILD_INSTALLER=OFF)")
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
    message(STATUS "  • Voice Engine: ✓ Enabled (Sherpa-ONNX: TTS + ASR)")
else()
    message(STATUS "  • Audio:        ✗ Disabled")
    message(STATUS "  • Voice Engine: ⊘ Disabled (requires DISCO_BUILD_AUDIO=ON)")
endif()

if(DISCO_BUILD_TESTS)
    message(STATUS "  • Tests:        ✓ Enabled")
else()
    message(STATUS "  • Tests:        ✗ Disabled")
endif()

if(DISCO_RUN_TESTS_ON_BUILD)
    message(STATUS "  • Test Runner:  ✓ Runs in full build")
else()
    message(STATUS "  • Test Runner:  ⊘ Manual (target: disco_run_all_tests)")
endif()

if(DISCO_BUILD_INSTALLER)
    message(STATUS "  • Installer:    ✓ Enabled")
else()
    message(STATUS "  • Installer:    ✗ Disabled")
endif()

message(STATUS "")
message(STATUS "═══════════════════════════════════════════════")
message(STATUS "")



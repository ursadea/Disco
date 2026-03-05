# CMakeLists.txt - Build System Instructions

## Purpose
CMake build configuration for Disco Flight Assistant. The build system is sophisticated but has dependency propagation issues that must be handled carefully.

## Critical Build Rules

### 1. Feature Flags (Use DISCO_*, not JESTER_*)
```cmake
option(DISCO_BUILD_TESTS "Build test suite" OFF)
option(DISCO_BUILD_AUDIO "Build with audio/voice support" ON)
option(DISCO_BUILD_UI "Build with wxWidgets UI" ON)

# ❌ WRONG - Don't create JESTER_* options
option(JESTER_BUILD_AUDIO "..." ON)  # BAD!

# ✅ CORRECT - Always use DISCO_* prefix
option(DISCO_BUILD_AUDIO "..." ON)
```

### 2. Required Link Libraries for Targets

**CRITICAL**: When creating executables or libraries that use certain disco_core functionality, you MUST link additional dependencies:

```cmake
# Template for new executables/tests:
add_executable(your_target source.cpp)
target_link_libraries(your_target
    PRIVATE
        disco_core
        ws2_32                    # Required if using DiscoExportInterface
        disco_voice_engine       # Required if DISCO_BUILD_AUDIO and using voice
        nlohmann_json::nlohmann_json
)

# If using Google Test:
target_link_libraries(your_test
    PRIVATE
        disco_core
        ws2_32
        GTest::gtest_main
)
```

### 3. WinSock Dependency (ws2_32)
**Any target that links disco_core and uses networking MUST link ws2_32:**

```cmake
# ❌ WRONG - Missing ws2_32 causes unresolved symbols:
add_executable(modes_demo modes_demo.cpp)
target_link_libraries(modes_demo PRIVATE disco_core)

# ✅ CORRECT - Always include ws2_32:
add_executable(modes_demo modes_demo.cpp)
target_link_libraries(modes_demo 
    PRIVATE 
        disco_core
        ws2_32  # Prevents bind(), Socket(), recv(), SendTo() link errors
)
```

### 4. Voice Engine Dependency
**When DISCO_BUILD_AUDIO is ON, link disco_voice_engine:**

```cmake
# ❌ WRONG - Using voice_manager.cpp without disco_voice_engine:
add_executable(audio_test audio_test.cpp)
target_link_libraries(audio_test PRIVATE disco_core)

# ✅ CORRECT - Include voice engine when using audio:
add_executable(audio_test audio_test.cpp)
target_link_libraries(audio_test 
    PRIVATE 
        disco_core
        disco_voice_engine  # Prevents DiscoASR/DiscoTTS link errors
        ws2_32
)
```

### 5. Gating Legacy/Stale Targets
```cmake
# Don't build stale targets by default
option(DISCO_BUILD_LEGACY_DEMOS "Build legacy demo targets" OFF)

if(DISCO_BUILD_LEGACY_DEMOS)
    add_executable(sequence_checklist_test ...)  # Has old API issues
endif()

# Or exclude entirely:
# add_executable(sequence_checklist_test ...)  # Commented out until fixed
```

## disco_core Library Structure

### Current State (Monolith)
```cmake
add_library(disco_core STATIC
    # Core
    src/core/Application.cpp
    src/core/Config.cpp
    
    # DCS integration (needs ws2_32!)
    src/dcs/DiscoExportInterface.cpp
    
    # Voice (needs disco_voice_engine when DISCO_BUILD_AUDIO!)
    $<$<BOOL:${DISCO_BUILD_AUDIO}>:src/audio/voice_manager.cpp>
    
    # ... many more sources
)

# Current issue: disco_core doesn't propagate these dependencies!
# Consumers must manually link ws2_32 and disco_voice_engine
```

### Future State (Recommended - not yet implemented)
```cmake
# Split into feature libraries:
add_library(disco_core_base STATIC src/core/...)
add_library(disco_core_dcs STATIC src/dcs/...)
add_library(disco_core_voice STATIC src/audio/...)
add_library(disco_core_ui STATIC src/ui/...)

# Each feature lib declares its own dependencies
target_link_libraries(disco_core_dcs PRIVATE ws2_32)
target_link_libraries(disco_core_voice PRIVATE disco_voice_engine)
```

## Architecture Requirements

### Platform
```cmake
# x64 only - enforce this:
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "32-bit builds are not supported. Use x64.")
endif()

# Force x64 linker
set(CMAKE_GENERATOR_PLATFORM x64)
```

### C++ Standard
```cmake
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
```

### Compiler
```cmake
# MSVC required (Visual Studio 2026)
if(NOT MSVC)
    message(WARNING "This project is designed for MSVC")
endif()
```

## Common CMake Patterns

### Adding New Executables
```cmake
add_executable(new_demo
    demos/new_demo.cpp
)

target_link_libraries(new_demo
    PRIVATE
        disco_core
        ws2_32                    # If using DCS interface
        disco_voice_engine       # If using audio
        nlohmann_json::nlohmann_json
)

# Copy data files at build time if needed
add_custom_command(TARGET new_demo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/data
        $<TARGET_FILE_DIR:new_demo>/data
)
```

### Adding New Tests
```cmake
if(DISCO_BUILD_TESTS)
    add_executable(new_test
        tests/new_test.cpp
    )
    
    target_link_libraries(new_test
        PRIVATE
            disco_core
            ws2_32
            GTest::gtest_main
    )
    
    add_test(NAME new_test COMMAND new_test)
endif()
```

### Adding New Source to disco_core
```cmake
# In src/CMakeLists.txt or main CMakeLists.txt:
add_library(disco_core STATIC
    # ... existing sources ...
    
    # Add new subsystem
    src/new_subsystem/NewClass.cpp
    src/new_subsystem/NewClass.h
    
    # Conditional sources
    $<$<BOOL:${DISCO_BUILD_UI}>:src/ui/NewPanel.cpp>
)
```

## Dependency Management

### FetchContent for Third-Party Libraries
```cmake
include(FetchContent)

FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.2
)

FetchContent_MakeAvailable(json)

# Then use:
target_link_libraries(your_target PRIVATE nlohmann_json::nlohmann_json)
```

### wxWidgets Setup
```cmake
if(DISCO_BUILD_UI)
    # wxWidgets requires setup script
    # See scripts/setup_wxwidgets.bat
    
    find_package(wxWidgets REQUIRED COMPONENTS core base)
    include(${wxWidgets_USE_FILE})
    
    target_link_libraries(DiscoFlightAssistant PRIVATE ${wxWidgets_LIBRARIES})
endif()
```

## Common Build Issues and Fixes

### Issue: Unresolved WinSock Symbols
```
error LNK2019: unresolved external symbol bind
error LNK2019: unresolved external symbol Socket
```
**Fix:** Add `ws2_32` to target_link_libraries

### Issue: Unresolved DiscoASR/DiscoTTS Symbols
```
error LNK2019: unresolved external symbol DiscoASR::Initialize
error LNK2019: unresolved external symbol DiscoTTS::Speak
```
**Fix:** Add `disco_voice_engine` to target_link_libraries

### Issue: Legacy API Symbol Mismatches
```
error LNK2019: unresolved external symbol SequenceRunner::Run
```
**Fix:** Update includes to use src/sequencing, not src/sequences

### Issue: Wrong Architecture
```
warning LNK4272: library machine type 'x86' conflicts with target machine 'x64'
```
**Fix:** Ensure all dependencies are x64, rebuild with correct arch

## Build Configuration Best Practices

### 1. Default Build Configuration
```cmake
# Good defaults for development:
option(DISCO_BUILD_TESTS "Build tests" ON)      # Enable tests
option(DISCO_BUILD_AUDIO "Build audio" ON)      # Enable audio
option(DISCO_BUILD_UI "Build UI" ON)            # Enable UI
option(DISCO_BUILD_LEGACY_DEMOS "Legacy" OFF)  # Disable broken demos
```

### 2. Output Directories
```cmake
# Consistent output for all targets
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
```

### 3. Data File Copying
```cmake
# Copy data files to output directory
add_custom_target(copy_data ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/data
        ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/data
    COMMENT "Copying data files to build directory"
)
```

## When Modifying Build Files

### Checklist:
1. ✅ Use DISCO_* option names, not JESTER_*
2. ✅ Link ws2_32 to targets using DiscoExportInterface
3. ✅ Link disco_voice_engine to targets using voice_manager
4. ✅ Enforce x64 architecture
5. ✅ Use C++20 standard
6. ✅ Gate stale/legacy targets with OFF-by-default options
7. ✅ Copy required data files to output directory
8. ✅ Add tests to CTest when creating new tests
9. ✅ Document any new dependencies in comments

### Before Committing:
1. Clean build with all options ON
2. Clean build with all options OFF
3. Verify tests pass with DISCO_BUILD_TESTS=ON
4. Check that stale targets are gated properly
5. Ensure no JESTER_* remnants

## Current Build System Issues
- disco_core is a monolith, doesn't propagate dependencies properly
- ws2_32 and disco_voice_engine must be manually linked by consumers
- Some legacy targets still in default build graph
- Macro naming drift (DISCO_* vs JESTER_*)
- Stale test targets reference removed APIs

## Recommended Remediation Path
1. **Phase A (Quick Fix)**: Gate legacy targets, document ws2_32/voice_engine requirements
2. **Phase B (Structural)**: Split disco_core into feature libraries
3. **Phase C (Cleanup)**: Remove legacy code, normalize naming

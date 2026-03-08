# CMakeLists.txt - Build System

## Critical Rules

### Feature Flags
```cmake
option(DISCO_BUILD_TESTS "..." OFF)
option(DISCO_BUILD_AUDIO "..." ON)
option(DISCO_BUILD_UI "..." ON)
# NEVER: option(JESTER_BUILD_AUDIO ...)
```

### Required Dependencies Template
```cmake
add_executable(target source.cpp)
target_link_libraries(target PRIVATE
    disco_core
    ws2_32                # REQUIRED if using DiscoExportInterface
    disco_voice_engine    # REQUIRED if DISCO_BUILD_AUDIO + using voice
    nlohmann_json::nlohmann_json
)
```

### Common Link Errors

| Error | Missing Dependency |
|-------|-------------------|
| bind(), Socket(), recv() unresolved | `ws2_32` |
| DiscoASR/DiscoTTS unresolved | `disco_voice_engine` |
| SequenceRunner unresolved | Wrong include (use src/sequencing) |

### Platform Requirements
```cmake
# Enforce x64
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "x64 only")
endif()
set(CMAKE_CXX_STANDARD 20)
```

### Gate Legacy Targets
```cmake
option(DISCO_BUILD_LEGACY_DEMOS "..." OFF)
if(DISCO_BUILD_LEGACY_DEMOS)
    add_executable(stale_target ...)  # Has API issues
endif()
```

## Adding New Targets

**Executable:**
```cmake
add_executable(new_demo demos/new_demo.cpp)
target_link_libraries(new_demo PRIVATE disco_core ws2_32 disco_voice_engine)
```

**Test:**
```cmake
if(DISCO_BUILD_TESTS)
    add_executable(new_test tests/new_test.cpp)
    target_link_libraries(new_test PRIVATE disco_core ws2_32 GTest::gtest_main)
    add_test(NAME new_test COMMAND new_test)
endif()
```

**Add source to disco_core:**
```cmake
add_library(disco_core STATIC
    # ... existing ...
    src/new/NewClass.cpp
    $<$<BOOL:${DISCO_BUILD_UI}>:src/ui/NewPanel.cpp>  # Conditional
)
```

## Current Issue
disco_core is monolith - doesn't propagate ws2_32/disco_voice_engine. Consumers must link manually.

## Checklist Before Committing
1. ✅ DISCO_* options only
2. ✅ ws2_32 linked where needed
3. ✅ disco_voice_engine linked where needed
4. ✅ x64 enforced
5. ✅ Legacy targets gated

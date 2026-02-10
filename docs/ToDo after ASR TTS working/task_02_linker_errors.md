# Task 2: Linker Error Resolution

## Common Linker Errors After miniaudio Migration

This guide addresses linker errors that occur after successful compilation.

## Error Category 1: Undefined Reference to miniaudio Functions

### Error: "undefined reference to ma_device_init"

**Symptom:**
```
undefined reference to `ma_device_init'
undefined reference to `ma_context_init'
undefined reference to `ma_context_uninit'
undefined reference to `ma_device_start'
```

**Cause:** MINIAUDIO_IMPLEMENTATION not defined, or implementation file not compiled

**Solution 1: Verify miniaudio_impl.cpp exists and is compiled**

```bash
# Check file exists
ls src/audio/miniaudio_impl.cpp

# Verify it's being compiled
cmake --build build --verbose 2>&1 | grep miniaudio_impl.cpp
# Should see: "Building CXX object ... miniaudio_impl.cpp.o"
```

**Solution 2: Explicitly add to CMakeLists.txt**

```cmake
# In CMakeLists.txt, explicitly list the file:
add_executable(jester
    src/main.cpp
    src/audio/miniaudio_impl.cpp  # ← Explicitly add this
    ${JESTER_SOURCES}
)
```

**Solution 3: Ensure MINIAUDIO_IMPLEMENTATION is defined**

**File: `src/audio/miniaudio_impl.cpp`**
```cpp
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

// Optionally add this to verify it's being compiled:
int __miniaudio_impl_guard = 1;
```

Then check if compiled:
```bash
nm build/CMakeFiles/jester.dir/src/audio/miniaudio_impl.cpp.o | grep miniaudio
# Should show many ma_* symbols
```

---

## Error Category 2: Windows Platform Libraries Missing

### Error: "undefined reference to __imp_*"

**Symptom:**
```
undefined reference to `__imp_CoTaskMemFree@4'
undefined reference to `__imp_CoInitializeEx@8'
undefined reference to `__imp_PropVariantClear@4'
undefined reference to `__imp_WideCharToMultiByte@32'
```

**Cause:** Missing Windows system libraries required by miniaudio

**Solution: Add Windows libraries to CMakeLists.txt**

```cmake
if(WIN32)
    target_link_libraries(jester PRIVATE
        # Windows Multimedia API
        winmm
        
        # COM/OLE libraries
        ole32
        oleaut32
        uuid
        
        # Additional Windows libraries for audio
        ksuser       # Kernel Streaming
        
        # If using WASAPI (recommended):
        # These are usually automatically linked by ole32
    )
endif()
```

**Alternative: More comprehensive Windows linking**

```cmake
if(WIN32)
    # Core audio libraries
    target_link_libraries(jester PRIVATE winmm)
    
    # COM support
    target_link_libraries(jester PRIVATE ole32 oleaut32 uuid)
    
    # Kernel Streaming
    target_link_libraries(jester PRIVATE ksuser)
    
    # Additional system libraries
    target_link_libraries(jester PRIVATE 
        advapi32     # Advanced API
        user32       # User interface
        gdi32        # Graphics (if using UI)
        shell32      # Shell API
    )
endif()
```

---

## Error Category 3: Linux Platform Libraries Missing

### Error: "undefined reference to dlopen/dlsym/pthread_create"

**Symptom:**
```
undefined reference to `dlopen'
undefined reference to `dlsym'
undefined reference to `dlclose'
undefined reference to `pthread_create'
undefined reference to `pthread_join'
```

**Cause:** Missing Linux system libraries

**Solution: Add Linux libraries to CMakeLists.txt**

```cmake
if(UNIX AND NOT APPLE)
    target_link_libraries(jester PRIVATE
        # Dynamic loading library
        ${CMAKE_DL_LIBS}   # Or 'dl' directly
        
        # POSIX threads
        pthread
        
        # Math library
        m
        
        # ALSA (Advanced Linux Sound Architecture)
        asound
    )
endif()
```

**If ALSA is missing, install it:**

```bash
# Ubuntu/Debian
sudo apt-get install libasound2-dev

# Fedora/RHEL
sudo dnf install alsa-lib-devel

# Arch
sudo pacman -S alsa-lib
```

**Find ALSA with pkg-config:**

```cmake
if(UNIX AND NOT APPLE)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(ALSA REQUIRED alsa)
    
    target_include_directories(jester PRIVATE ${ALSA_INCLUDE_DIRS})
    target_link_libraries(jester PRIVATE ${ALSA_LIBRARIES})
    
    # Also add standard libraries
    target_link_libraries(jester PRIVATE pthread ${CMAKE_DL_LIBS} m)
endif()
```

---

## Error Category 4: macOS Platform Libraries Missing

### Error: "Undefined symbols for architecture x86_64/arm64"

**Symptom:**
```
Undefined symbols for architecture arm64:
  "_AudioObjectGetPropertyData", referenced from:
      _ma_context_enumerate_devices__coreaudio
  "_AudioQueueAllocateBuffer", referenced from:
      _ma_device_init__coreaudio
```

**Cause:** Missing macOS frameworks

**Solution: Add macOS frameworks to CMakeLists.txt**

```cmake
if(APPLE)
    find_library(COREAUDIO_LIBRARY CoreAudio REQUIRED)
    find_library(COREFOUNDATION_LIBRARY CoreFoundation REQUIRED)
    find_library(AUDIOTOOLBOX_LIBRARY AudioToolbox REQUIRED)
    
    target_link_libraries(jester PRIVATE
        ${COREAUDIO_LIBRARY}
        ${COREFOUNDATION_LIBRARY}
        ${AUDIOTOOLBOX_LIBRARY}
    )
    
    # Also add threading support
    target_link_libraries(jester PRIVATE pthread)
endif()
```

**Alternative: Simpler approach**

```cmake
if(APPLE)
    target_link_libraries(jester PRIVATE
        "-framework CoreAudio"
        "-framework CoreFoundation"
        "-framework AudioToolbox"
        pthread
    )
endif()
```

---

## Error Category 5: Multiple Definition Errors

### Error: "multiple definition of ma_*"

**Symptom:**
```
multiple definition of `ma_device_init'
first defined here
```

**Cause:** MINIAUDIO_IMPLEMENTATION defined in multiple files

**Solution: Ensure only ONE implementation file**

**Check for multiple definitions:**
```bash
# Search for MINIAUDIO_IMPLEMENTATION
grep -r "MINIAUDIO_IMPLEMENTATION" src/

# Should ONLY appear in src/audio/miniaudio_impl.cpp
# If it appears elsewhere, REMOVE IT
```

**Correct structure:**

```
src/audio/
├── miniaudio_impl.cpp         ← ONLY file with MINIAUDIO_IMPLEMENTATION
├── audio_device_manager.h     ← Just #include "miniaudio.h"
├── audio_device_manager.cpp   ← Just #include "miniaudio.h"
├── audio_input.h              ← Just #include "miniaudio.h"
├── audio_input.cpp            ← Just #include "miniaudio.h"
├── audio_output.h             ← Just #include "miniaudio.h"
└── audio_output.cpp           ← Just #include "miniaudio.h"
```

---

## Error Category 6: Mixing Debug/Release Libraries

### Error: "cannot find -lportaudio_static" or library mismatch

**Symptom:**
```
cannot find -lportaudio_static
cannot find -lrtaudio
```

**Cause:** Old libraries still referenced in build system

**Solution: Clean rebuild**

```bash
# Nuclear option - delete everything
rm -rf build/
rm -rf cmake-build-*/
rm -rf out/

# Delete CMake cache
rm CMakeCache.txt
rm -rf CMakeFiles/

# Reconfigure from scratch
cmake -B build -DCMAKE_BUILD_TYPE=Release

# Build
cmake --build build --config Release
```

**Check for old library references:**
```bash
grep -r "portaudio" CMakeLists.txt cmake/
grep -r "rtaudio" CMakeLists.txt cmake/

# Should return ZERO results
```

---

## Error Category 7: Missing Object Files

### Error: "No rule to make target ... miniaudio_impl.cpp.o"

**Symptom:**
```
make[2]: *** No rule to make target 'CMakeFiles/jester.dir/src/audio/miniaudio_impl.cpp.o'
```

**Cause:** CMake doesn't know about the file

**Solution 1: Use GLOB to auto-discover**

```cmake
file(GLOB_RECURSE JESTER_SOURCES
    "src/core/*.cpp"
    "src/ui/*.cpp"
    "src/audio/*.cpp"  # ← This should pick up miniaudio_impl.cpp
    "src/asr/*.cpp"
    "src/tts/*.cpp"
    "src/conversation/*.cpp"
    "src/modes/*.cpp"
    "src/aircraft/*.cpp"
    "src/sequencing/*.cpp"
    "src/dcs/*.cpp"
)

add_executable(jester src/main.cpp ${JESTER_SOURCES})
```

**Solution 2: Explicitly list it**

```cmake
add_executable(jester
    src/main.cpp
    src/audio/miniaudio_impl.cpp
    src/audio/audio_device_manager.cpp
    src/audio/audio_input.cpp
    src/audio/audio_output.cpp
    src/audio/audio_manager.cpp
    # ... other sources
)
```

**Solution 3: Reconfigure CMake**

```bash
# Force CMake to reconfigure
rm -rf build/
cmake -B build
```

---

## Complete Platform-Specific CMake Configuration

### Universal CMakeLists.txt Audio Section

Add this to your `CMakeLists.txt`:

```cmake
# ========================================
# Platform-Specific Audio Libraries
# ========================================

if(WIN32)
    # Windows: WASAPI/DirectSound support
    target_link_libraries(jester PRIVATE
        winmm          # Windows Multimedia
        ole32          # COM support
        oleaut32       # OLE Automation
        uuid           # UUID library
        ksuser         # Kernel Streaming
    )
    
    message(STATUS "Audio backend: WASAPI/DirectSound (Windows)")
    
elseif(APPLE)
    # macOS: CoreAudio support
    find_library(COREAUDIO_LIBRARY CoreAudio REQUIRED)
    find_library(COREFOUNDATION_LIBRARY CoreFoundation REQUIRED)
    find_library(AUDIOTOOLBOX_LIBRARY AudioToolbox REQUIRED)
    
    target_link_libraries(jester PRIVATE
        ${COREAUDIO_LIBRARY}
        ${COREFOUNDATION_LIBRARY}
        ${AUDIOTOOLBOX_LIBRARY}
        pthread
    )
    
    message(STATUS "Audio backend: CoreAudio (macOS)")
    
elseif(UNIX)
    # Linux: ALSA/PulseAudio support
    find_package(PkgConfig REQUIRED)
    
    # Try to find ALSA
    pkg_check_modules(ALSA alsa)
    
    if(ALSA_FOUND)
        target_include_directories(jester PRIVATE ${ALSA_INCLUDE_DIRS})
        target_link_directories(jester PRIVATE ${ALSA_LIBRARY_DIRS})
        target_link_libraries(jester PRIVATE ${ALSA_LIBRARIES})
        message(STATUS "Audio backend: ALSA (Linux)")
    else()
        message(WARNING "ALSA not found - install libasound2-dev")
    endif()
    
    # Add standard Linux libraries
    target_link_libraries(jester PRIVATE
        pthread
        ${CMAKE_DL_LIBS}  # Dynamic loading (dl)
        m                 # Math library
    )
    
endif()

message(STATUS "Audio library: miniaudio (header-only)")
```

---

## Verification After Linking

### Step 1: Verify symbols are present

**Linux/macOS:**
```bash
# Check if miniaudio symbols are in the binary
nm build/jester | grep ma_device_init
# Should show: T ma_device_init (T = defined in text section)

# Check if miniaudio implementation is linked
nm build/jester | grep ma_ | head -20
# Should show many ma_* symbols
```

**Windows:**
```powershell
# Use dumpbin (part of Visual Studio)
dumpbin /SYMBOLS build\Release\jester.exe | findstr ma_device
```

### Step 2: Verify platform libraries are linked

**Linux:**
```bash
ldd build/jester
# Should show:
# libasound.so.2 => /lib/x86_64-linux-gnu/libasound.so.2
# libpthread.so.0 => /lib/x86_64-linux-gnu/libpthread.so.0
```

**macOS:**
```bash
otool -L build/jester
# Should show:
# /System/Library/Frameworks/CoreAudio.framework/Versions/A/CoreAudio
# /System/Library/Frameworks/AudioToolbox.framework/Versions/A/AudioToolbox
```

**Windows:**
```powershell
dumpbin /DEPENDENTS build\Release\jester.exe
# Should show:
# winmm.dll
# ole32.dll
```

### Step 3: Test linking with minimal program

Create `test/test_link.cpp`:

```cpp
#include "miniaudio.h"
#include <iostream>

int main() {
    ma_context context;
    
    if (ma_context_init(NULL, 0, NULL, &context) != MA_SUCCESS) {
        std::cerr << "Failed to initialize context" << std::endl;
        return 1;
    }
    
    std::cout << "miniaudio linked successfully!" << std::endl;
    
    ma_context_uninit(&context);
    return 0;
}
```

**Build test:**
```bash
# Add to CMakeLists.txt:
add_executable(test_link test/test_link.cpp src/audio/miniaudio_impl.cpp)
target_include_directories(test_link PRIVATE external/miniaudio)

# Build
cmake --build build --target test_link

# Run
./build/test_link
# Should print: "miniaudio linked successfully!"
```

---

## Linker Error Fix Checklist

### Phase 1: Verify Implementation
- [ ] miniaudio_impl.cpp exists in src/audio/
- [ ] MINIAUDIO_IMPLEMENTATION defined ONLY in miniaudio_impl.cpp
- [ ] miniaudio_impl.cpp is being compiled (check build output)
- [ ] No other files have MINIAUDIO_IMPLEMENTATION

### Phase 2: Platform Libraries (Windows)
- [ ] winmm linked
- [ ] ole32 linked
- [ ] oleaut32 linked
- [ ] uuid linked
- [ ] ksuser linked

### Phase 3: Platform Libraries (Linux)
- [ ] ALSA found (pkg-config)
- [ ] pthread linked
- [ ] dl (CMAKE_DL_LIBS) linked
- [ ] m (math) linked

### Phase 4: Platform Libraries (macOS)
- [ ] CoreAudio framework linked
- [ ] CoreFoundation framework linked
- [ ] AudioToolbox framework linked
- [ ] pthread linked

### Phase 5: Clean Build
- [ ] Delete build/ directory
- [ ] Delete CMake cache
- [ ] Reconfigure: cmake -B build
- [ ] Rebuild: cmake --build build
- [ ] Verify no old library references

### Phase 6: Verification
- [ ] nm/dumpbin shows ma_* symbols
- [ ] ldd/otool shows platform libraries
- [ ] test_link compiles and runs
- [ ] No linker errors in output

---

## If Still Getting Linker Errors

**Capture detailed linker output:**

```bash
# Verbose linking
cmake --build build --verbose 2>&1 | tee link_log.txt

# Look for the link command
grep "Linking CXX executable" link_log.txt -A 50

# Check what libraries are actually being linked
```

**Check what CMake thinks it's linking:**

```bash
# Look at the link.txt file
cat build/CMakeFiles/jester.dir/link.txt

# Should show all the libraries
```

**Common fixes:**

1. **Missing library path:** Add `target_link_directories()`
2. **Wrong library name:** Check library exists with `find_library()`
3. **Static vs dynamic:** Ensure consistent linkage

---

**This should resolve all linker errors. If you're still stuck, send me the exact link command and error messages!**


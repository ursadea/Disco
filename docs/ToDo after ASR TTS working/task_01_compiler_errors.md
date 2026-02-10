# Task 1: Compiler Error Resolution

## Common Compilation Errors After miniaudio Migration

This guide addresses the most common compilation errors when migrating to miniaudio.

## Error Category 1: MINIAUDIO_IMPLEMENTATION Issues

### Error: "Multiple definition of ma_* functions"

**Symptom:**
```
error: multiple definition of 'ma_device_init'
error: multiple definition of 'ma_context_init'
```

**Cause:** `MINIAUDIO_IMPLEMENTATION` defined in multiple .cpp files

**Solution:**

**Define MINIAUDIO_IMPLEMENTATION in ONLY ONE file:**

**File: `src/audio/miniaudio_impl.cpp` (CREATE THIS NEW FILE)**

```cpp
// miniaudio_impl.cpp - Implementation file for miniaudio
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

// That's it! This file just implements miniaudio functions
```

**File: `src/audio/audio_device_manager.h`**

```cpp
// REMOVE THIS LINE:
// #define MINIAUDIO_IMPLEMENTATION  // ← DELETE

// Just include the header:
#include "miniaudio.h"  // ← Keep this
```

**Do the same for ALL audio headers:**
- audio_device_manager.h → Remove `#define MINIAUDIO_IMPLEMENTATION`
- audio_input.h → Remove `#define MINIAUDIO_IMPLEMENTATION`
- audio_output.h → Remove `#define MINIAUDIO_IMPLEMENTATION`

**Update CMakeLists.txt to include the new file:**

```cmake
file(GLOB_RECURSE JESTER_SOURCES
    "src/core/*.cpp"
    "src/ui/*.cpp"
    "src/audio/*.cpp"          # ← This will pick up miniaudio_impl.cpp
    "src/asr/*.cpp"
    "src/tts/*.cpp"
    "src/conversation/*.cpp"
    "src/modes/*.cpp"
    "src/aircraft/*.cpp"
    "src/sequencing/*.cpp"
    "src/dcs/*.cpp"
)
```

**Summary:**
- ✅ Define `MINIAUDIO_IMPLEMENTATION` in ONE .cpp file only
- ✅ All headers just `#include "miniaudio.h"` without the define

---

## Error Category 2: Missing Include Path

### Error: "miniaudio.h: No such file or directory"

**Symptom:**
```
fatal error: miniaudio.h: No such file or directory
 #include "miniaudio.h"
          ^~~~~~~~~~~~~
```

**Cause:** Include path not set correctly or miniaudio.h not downloaded

**Solution 1: Verify miniaudio.h exists**

```bash
ls -la external/miniaudio/miniaudio.h
# Should show ~350KB file

# If missing, download manually:
mkdir -p external/miniaudio
curl -L -o external/miniaudio/miniaudio.h \
  "https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h"
```

**Solution 2: Fix include path in CMakeLists.txt**

```cmake
# Make sure this is present:
target_include_directories(jester PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/external/nuklear
    ${CMAKE_SOURCE_DIR}/external/json
    ${CMAKE_SOURCE_DIR}/external/readerwriterqueue
    ${CMAKE_SOURCE_DIR}/external/miniaudio  # ← MUST BE HERE
)
```

**Solution 3: Use relative include in source files**

If absolute path doesn't work, use relative:

```cpp
// Instead of:
#include "miniaudio.h"

// Use:
#include "../external/miniaudio/miniaudio.h"
```

---

## Error Category 3: C++ std::memset Issues

### Error: "memset was not declared in this scope"

**Symptom:**
```
error: 'memset' was not declared in this scope
     std::memset(&context_, 0, sizeof(context_));
```

**Cause:** Missing <cstring> include

**Solution:**

Add to ALL audio implementation files:

```cpp
#include <cstring>  // For std::memset, std::memcpy
```

**Files to update:**
- audio_device_manager.cpp
- audio_input.cpp
- audio_output.cpp

---

## Error Category 4: Atomic Include Issues

### Error: "atomic was not declared"

**Symptom:**
```
error: 'atomic' is not a member of 'std'
```

**Cause:** Missing <atomic> include

**Solution:**

Add to header files:

```cpp
#include <atomic>
```

**Files to update:**
- audio_input.h
- audio_output.h

---

## Error Category 5: ReaderWriterQueue Issues

### Error: "ReaderWriterQueue: No such file"

**Symptom:**
```
fatal error: readerwriterqueue.h: No such file or directory
```

**Solution 1: Download the header**

```bash
mkdir -p external/readerwriterqueue
curl -L -o external/readerwriterqueue/readerwriterqueue.h \
  "https://raw.githubusercontent.com/cameron314/readerwriterqueue/master/readerwriterqueue.h"
```

**Solution 2: Fix include path**

```cpp
// In audio_output.h, change:
#include "../external/readerwriterqueue/readerwriterqueue.h"

// To:
#include "readerwriterqueue.h"
```

**Make sure CMakeLists.txt has:**
```cmake
target_include_directories(jester PRIVATE
    ${CMAKE_SOURCE_DIR}/external/readerwriterqueue  # ← Add this
)
```

---

## Error Category 6: Log Manager Include Issues

### Error: "log_manager.h: No such file"

**Symptom:**
```
fatal error: core/log_manager.h: No such file or directory
```

**Solution:**

Use correct relative path:

```cpp
// In audio subsystem files, use:
#include "../core/log_manager.h"

// Not:
#include "core/log_manager.h"
```

---

## Error Category 7: ma_format_f32 Issues

### Error: "ma_format_f32 was not declared"

**Symptom:**
```
error: 'ma_format_f32' was not declared in this scope
```

**Cause:** Old version of miniaudio or wrong include

**Solution:**

Ensure you're using the latest miniaudio:

```bash
# Re-download latest version
curl -L -o external/miniaudio/miniaudio.h \
  "https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h"
```

Check miniaudio version in the file:
```bash
head -20 external/miniaudio/miniaudio.h | grep VERSION
```

Should be v0.11.x or later.

---

## Error Category 8: Windows-Specific Errors

### Error: "Undefined reference to __imp_*"

**Symptom:**
```
undefined reference to `__imp_CoTaskMemFree'
undefined reference to `__imp_CoInitializeEx'
```

**Cause:** Missing Windows libraries for audio

**Solution:**

Add Windows libraries to CMakeLists.txt:

```cmake
if(WIN32)
    target_link_libraries(jester PRIVATE 
        winmm      # Windows Multimedia API
        ole32      # COM library
        uuid       # UUID library
    )
endif()
```

---

## Error Category 9: Linux-Specific Errors

### Error: "undefined reference to dlopen/dlsym"

**Symptom:**
```
undefined reference to `dlopen'
undefined reference to `dlsym'
```

**Cause:** Missing dynamic loading library

**Solution:**

Add to CMakeLists.txt:

```cmake
if(UNIX AND NOT APPLE)
    target_link_libraries(jester PRIVATE 
        dl         # Dynamic loading
        pthread    # POSIX threads
        m          # Math library
    )
endif()
```

---

## Error Category 10: Method Signature Mismatches

### Error: "no matching function for call to..."

**Symptom:**
```
error: no matching function for call to 'AudioInput::Start(void (*)(const float*, size_t))'
```

**Cause:** Callback signature doesn't match

**Solution:**

Ensure callback types match exactly:

```cpp
// AudioInput.h
using AudioCallback = std::function<void(const float* samples, size_t sample_count)>;

// When calling:
audio_input.Start([](const float* samples, size_t count) {
    // Process samples
});
```

---

## Complete Compilation Fix Checklist

### Phase 1: File Structure
- [ ] Create `src/audio/miniaudio_impl.cpp`
- [ ] Add `MINIAUDIO_IMPLEMENTATION` ONLY in miniaudio_impl.cpp
- [ ] Remove `MINIAUDIO_IMPLEMENTATION` from all headers
- [ ] Verify miniaudio.h exists in external/miniaudio/

### Phase 2: Includes
- [ ] Add `#include <cstring>` to all audio .cpp files
- [ ] Add `#include <atomic>` to audio_input.h and audio_output.h
- [ ] Fix all include paths (use relative paths if needed)
- [ ] Verify readerwriterqueue.h is present

### Phase 3: CMake Configuration
- [ ] Add miniaudio to target_include_directories
- [ ] Add readerwriterqueue to target_include_directories
- [ ] Add Windows libraries (winmm, ole32, uuid) if on Windows
- [ ] Add Linux libraries (dl, pthread, m) if on Linux

### Phase 4: Platform-Specific
- [ ] Test on Windows: ensure winmm linked
- [ ] Test on Linux: ensure dl, pthread linked
- [ ] Test on macOS: ensure AudioToolbox framework linked

### Phase 5: Rebuild
```bash
# Clean build
rm -rf build/
cmake -B build
cmake --build build 2>&1 | tee build_log.txt

# Check for errors
grep "error:" build_log.txt
```

---

## Quick Fix Script

**For Linux/macOS:**

```bash
#!/bin/bash
# quick_fix.sh

echo "Applying miniaudio compilation fixes..."

# 1. Create miniaudio implementation file
cat > src/audio/miniaudio_impl.cpp << 'EOF'
// miniaudio implementation file
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
EOF

# 2. Remove MINIAUDIO_IMPLEMENTATION from headers
sed -i 's/#define MINIAUDIO_IMPLEMENTATION//g' src/audio/*.h

# 3. Add missing includes
for file in src/audio/*.cpp; do
    if ! grep -q "#include <cstring>" "$file"; then
        sed -i '1i #include <cstring>' "$file"
    fi
done

# 4. Download miniaudio if missing
if [ ! -f external/miniaudio/miniaudio.h ]; then
    mkdir -p external/miniaudio
    curl -L -o external/miniaudio/miniaudio.h \
      "https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h"
fi

# 5. Download readerwriterqueue if missing
if [ ! -f external/readerwriterqueue/readerwriterqueue.h ]; then
    mkdir -p external/readerwriterqueue
    curl -L -o external/readerwriterqueue/readerwriterqueue.h \
      "https://raw.githubusercontent.com/cameron314/readerwriterqueue/master/readerwriterqueue.h"
fi

echo "Fixes applied! Now run: cmake -B build && cmake --build build"
```

**For Windows (PowerShell):**

```powershell
# quick_fix.ps1

Write-Host "Applying miniaudio compilation fixes..."

# 1. Create miniaudio implementation file
@"
// miniaudio implementation file
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
"@ | Out-File -FilePath "src/audio/miniaudio_impl.cpp" -Encoding UTF8

# 2. Remove MINIAUDIO_IMPLEMENTATION from headers
Get-ChildItem src/audio/*.h | ForEach-Object {
    (Get-Content $_.FullName) -replace '#define MINIAUDIO_IMPLEMENTATION', '' | 
    Set-Content $_.FullName
}

# 3. Download miniaudio if missing
if (!(Test-Path "external/miniaudio/miniaudio.h")) {
    New-Item -ItemType Directory -Force -Path "external/miniaudio"
    Invoke-WebRequest -Uri "https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h" `
        -OutFile "external/miniaudio/miniaudio.h"
}

# 4. Download readerwriterqueue if missing
if (!(Test-Path "external/readerwriterqueue/readerwriterqueue.h")) {
    New-Item -ItemType Directory -Force -Path "external/readerwriterqueue"
    Invoke-WebRequest -Uri "https://raw.githubusercontent.com/cameron314/readerwriterqueue/master/readerwriterqueue.h" `
        -OutFile "external/readerwriterqueue/readerwriterqueue.h"
}

Write-Host "Fixes applied! Now run: cmake -B build; cmake --build build"
```

---

## If Still Getting Errors

If you're still getting compilation errors after applying these fixes:

1. **Capture full error output:**
```bash
cmake --build build 2>&1 | tee full_errors.txt
```

2. **Share the specific errors** - I can provide targeted fixes

3. **Check miniaudio version:**
```bash
grep "VERSION" external/miniaudio/miniaudio.h | head -5
```

4. **Verify all files are present:**
```bash
ls -la external/miniaudio/miniaudio.h
ls -la external/readerwriterqueue/readerwriterqueue.h
ls -la src/audio/miniaudio_impl.cpp
```

---

**This should resolve 95% of compilation errors. If you're still stuck, send me the exact error messages and I'll create targeted fixes!**


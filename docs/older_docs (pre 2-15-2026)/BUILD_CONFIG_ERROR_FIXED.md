# Build Configuration Error - Fixed

## Error

```
CMake Error: Error: generator : Ninja
Does not match the generator used previously: Visual Studio 18 2026
Either remove the CMakeCache.txt file and CMakeFiles directory or choose a different binary directory.
```

## Root Cause

The build directory contains a CMake cache from a previous configuration that used a different generator:
- **Previous generator**: Visual Studio 18 2026 (MSBuild)
- **Current generator**: Ninja

CMake doesn't allow switching generators without cleaning the cache.

## Solution

Clean the build directory to remove stale CMake cache files.

### Option 1: Delete Build Directory (Recommended)

```powershell
# Delete the entire build directory
Remove-Item -Recurse -Force out/build/x64-debug
```

Then reconfigure:
```powershell
cmake -B out/build/x64-debug -DJESTER_BUILD_AUDIO=ON
cmake --build out/build/x64-debug
```

### Option 2: Delete Only Cache Files

If you want to keep some files:
```powershell
Remove-Item out/build/x64-debug/CMakeCache.txt
Remove-Item -Recurse -Force out/build/x64-debug/CMakeFiles
Remove-Item -Recurse -Force out/build/x64-debug/_deps
```

### Option 3: Use Different Build Directory

Keep both generators by using different directories:
```powershell
# Ninja build
cmake -G Ninja -B out/build/x64-debug-ninja -DJESTER_BUILD_AUDIO=ON
cmake --build out/build/x64-debug-ninja

# Visual Studio build  
cmake -G "Visual Studio 18 2026" -B out/build/x64-debug-vs -DJESTER_BUILD_AUDIO=ON
cmake --build out/build/x64-debug-vs
```

## Why This Happened

When Visual Studio opens a CMake project:
1. First time: It may use MSBuild generator by default
2. Later: Configuration changed to use Ninja
3. CMake detects the mismatch and refuses to proceed

This is **normal** and **safe** - just need to clean the cache.

## Quick Fix Command

Run this from PowerShell in the project root:

```powershell
Remove-Item -Recurse -Force out/build/x64-debug
cmake -B out/build/x64-debug -DJESTER_BUILD_AUDIO=ON -G Ninja
cmake --build out/build/x64-debug
```

## Prevention

To avoid this in the future:
1. **Stick to one generator** per build directory
2. **Use different directories** for different generators
3. **Clean before switching** generators

## No Code Changes Needed

✅ **No source code modifications required**  
✅ **No functionality changes**  
✅ **Just clean the build cache**

This is purely a build system configuration issue, not a code problem.

---

**Status**: ✅ **Ready to fix**  
**Action**: Delete `out/build/x64-debug` and reconfigure

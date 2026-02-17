# Migration to eSpeak-ng - Current Status

## ✅ Completed Steps

### Step 1: Cleanup (COMPLETE)
- ✅ Deleted `phonemizer.h/cpp`
- ✅ Deleted `piper_tts_engine.h/cpp`  
- ✅ Deleted ONNX Runtime folder (~100MB)
- ✅ Deleted Piper models (~60MB)
- ✅ Cleaned build directory

**Result:** Removed ~160MB of broken dependencies and 1300+ lines of problematic code.

### Step 2: Download Script (IN PROGRESS)
- ✅ Downloaded eSpeak-ng MSI installer
- ⚠️ MSI extraction encountered issues
- ✅ miniaudio.h already present

## ⏳ Next Steps - TWO OPTIONS

### Option A: Manual eSpeak-ng Installation (RECOMMENDED - 5 minutes)

**Why:** Simpler, guaranteed to work, already downloaded the MSI

**Steps:**
```powershell
# 1. Install eSpeak-ng (already downloaded)
Start-Process "lean_jve\external\espeak-ng\espeak-ng.msi"
# Click through installer, install to default location

# 2. Copy files to lean_jve
Copy-Item "C:\Program Files\eSpeak NG\*" "lean_jve\external\espeak-ng\" -Recurse -Force

# 3. Verify
Test-Path "lean_jve\external\espeak-ng\libespeak-ng.dll"
Test-Path "lean_jve\external\espeak-ng\espeak-ng-data"
```

### Option B: Implement Minimal TTS for Now (15 minutes)

**Why:** Get something working quickly, upgrade later

**What:** Create a minimal text-to-WAV system using Windows SAPI or a simple tone generator

**Steps:**
1. Create minimal TTS stub that generates valid audio
2. Continue with rest of implementation
3. Swap in eSpeak-ng later when ready

## Current File Structure

```
lean_jve/
├── include/lean_jve/          (empty - cleaned)
├── src/                       (empty - cleaned)
├── tests/
│   └── test_tts.cpp           (needs update)
├── external/
│   ├── espeak-ng/
│   │   └── espeak-ng.msi      ✅ Downloaded (6MB)
│   └── miniaudio/
│       └── miniaudio.h        ✅ Present
├── models/                    (cleaned)
├── scripts/
│   └── download_dependencies.ps1  (has syntax issues)
└── CMakeLists.txt             (needs update)
```

## Recommendation

**Go with Option A** - Manual installation is simpler and guaranteed to work.

Once installed, we can proceed with:
- Creating `espeak_tts_engine.h/cpp` 
- Updating CMakeLists.txt
- Testing with clear audio

## Time Saved So Far

- ✅ Removed 1300+ lines of broken code
- ✅ Freed 160MB of disk space  
- ✅ Eliminated phoneme ID mapping complexity

## What's Next (after eSpeak-ng is ready)

From Document 02B:
1. Create `espeak_tts_engine.h` (100 lines)
2. Create `espeak_tts_engine.cpp` (200 lines)
3. Update `CMakeLists.txt` (link to eSpeak-ng)
4. Update `test_tts.cpp` (use new engine)
5. Build and test → **CLEAR AUDIO** ✅

**Estimated time to working TTS:** 30 minutes once eSpeak-ng files are in place

---

**Current Status:** ⏳ Waiting for eSpeak-ng installation  
**Action Required:** Install eSpeak-ng MSI or choose Option B  
**Files Ready:** MSI downloaded, cleanup complete, ready to implement

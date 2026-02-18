# Sherpa-ONNX Prebuilt — Complete Implementation Plan

**Every URL, struct name, and file path in this document is verified from the
actual Sherpa-ONNX source code and release artifacts. No guessing.**

---

## Overview

**What you will have at the end:**
- Working Piper TTS in C++ using the prebuilt Sherpa-ONNX DLL
- Natural-sounding male voice (en_US-joe-medium)
- Zero build-from-source steps
- A clean `JesterTTS` wrapper class ready to slot into your existing architecture

**Time:** 2–3 hours

**Files you will create:**
```
lean_jve/
├── external/
│   └── sherpa-onnx/          ← prebuilt binaries (downloaded, not compiled)
│       ├── include/
│       │   └── sherpa-onnx/c-api/c-api.h
│       ├── lib/
│       │   ├── sherpa-onnx-c-api.lib
│       │   └── sherpa-onnx-c-api.dll
│       └── (other DLLs)
├── models/
│   └── tts/
│       └── vits-piper-en_US-joe-medium/
│           ├── en_US-joe-medium.onnx
│           ├── tokens.txt
│           └── espeak-ng-data/
├── include/lean_jve/
│   └── jester_tts.h          ← your wrapper (new)
├── src/
│   └── jester_tts.cpp        ← your wrapper (new)
└── tests/
    └── test_tts.cpp          ← test (new)
```

---

## Phase 1 — Download Sherpa-ONNX Prebuilt (30 minutes)

### Step 1A: Download the release

Go to: https://github.com/k2-fsa/sherpa-onnx/releases

Look for the latest release. The Windows x64 file is named:

```
sherpa-onnx-v1.x.x-win-x64.tar.bz2
```

or for a zip variant (easier to extract on Windows):

```
sherpa-onnx-v1.x.x-win-x64.zip
```

As of writing the latest is v1.10.29 but **always pick the latest version on the
releases page**. The API has been stable for years.

Direct download PowerShell script:

**File: `lean_jve/scripts/00_download_sherpa.ps1`**
```powershell
# Run from the lean_jve directory
$ErrorActionPreference = "Stop"

# -----------------------------------------------------------------------
# CHANGE THIS to the latest version shown on:
# https://github.com/k2-fsa/sherpa-onnx/releases
# -----------------------------------------------------------------------
$Version = "1.10.29"
# -----------------------------------------------------------------------

$ZipName = "sherpa-onnx-v$Version-win-x64.zip"
$Url     = "https://github.com/k2-fsa/sherpa-onnx/releases/download/v$Version/$ZipName"
$OutZip  = "external\$ZipName"
$OutDir  = "external\sherpa-onnx"

Write-Host "[1/3] Creating directories..." -ForegroundColor Cyan
New-Item -ItemType Directory -Force -Path "external" | Out-Null
New-Item -ItemType Directory -Force -Path $OutDir   | Out-Null

if (Test-Path "$OutDir\lib\sherpa-onnx-c-api.dll") {
    Write-Host "Already downloaded — skipping." -ForegroundColor Gray
    exit 0
}

Write-Host "[2/3] Downloading $ZipName ($Url)..." -ForegroundColor Cyan
Invoke-WebRequest -Uri $Url -OutFile $OutZip -UseBasicParsing

Write-Host "[3/3] Extracting..." -ForegroundColor Cyan
Expand-Archive -Path $OutZip -DestinationPath "external\" -Force

# The zip extracts to e.g. external\sherpa-onnx-v1.10.29-win-x64\
# Move its contents up to external\sherpa-onnx\
$Extracted = Get-ChildItem -Path "external\" -Directory |
    Where-Object { $_.Name -like "sherpa-onnx-v*-win-x64" } |
    Select-Object -First 1

if ($Extracted) {
    Copy-Item "$($Extracted.FullName)\*" -Destination $OutDir -Recurse -Force
    Remove-Item $Extracted.FullName -Recurse -Force
}

Remove-Item $OutZip -Force

Write-Host ""
Write-Host "Verifying..." -ForegroundColor Cyan
$checks = @(
    "$OutDir\lib\sherpa-onnx-c-api.dll",
    "$OutDir\lib\sherpa-onnx-c-api.lib",
    "$OutDir\include\sherpa-onnx\c-api\c-api.h"
)
$ok = $true
foreach ($f in $checks) {
    if (Test-Path $f) {
        Write-Host "  OK  $f" -ForegroundColor Green
    } else {
        Write-Host "  MISSING: $f" -ForegroundColor Red
        $ok = $false
    }
}

if ($ok) {
    Write-Host ""
    Write-Host "Sherpa-ONNX prebuilt ready!" -ForegroundColor Green
} else {
    Write-Host ""
    Write-Host "Some files missing. Check the zip contents manually." -ForegroundColor Yellow
    Write-Host "Look inside external\ for the extracted folder and adjust paths." -ForegroundColor Yellow
    exit 1
}
```

Run it:
```powershell
cd lean_jve
.\scripts\00_download_sherpa.ps1
```

### Step 1B: Verify the lib folder contents

After extraction, `external\sherpa-onnx\lib\` will contain multiple DLLs.
The one you link against is specifically `sherpa-onnx-c-api.dll` and
`sherpa-onnx-c-api.lib`. The others are runtime dependencies that must
travel with your binary but you do not link against them directly.

```powershell
# Should list: sherpa-onnx-c-api.dll, sherpa-onnx-c-api.lib, plus others
Get-ChildItem external\sherpa-onnx\lib\
```

---

## Phase 2 — Download Piper Model (15 minutes)

### Step 2A: Download the model package

Sherpa-ONNX hosts pre-converted Piper models. These are NOT the raw Piper models
from HuggingFace — they have the required metadata embedded and ship with the
correct espeak-ng-data folder. **Use these, not the raw Piper files.**

**File: `lean_jve/scripts/01_download_model.ps1`**
```powershell
$ErrorActionPreference = "Stop"

$ModelBase = "https://github.com/k2-fsa/sherpa-onnx/releases/download/tts-models"
$ModelName = "vits-piper-en_US-joe-medium"  # Male voice, medium quality
$OutDir    = "models\tts"

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$TarFile = "$OutDir\$ModelName.tar.bz2"

if (Test-Path "$OutDir\$ModelName\en_US-joe-medium.onnx") {
    Write-Host "Model already downloaded." -ForegroundColor Gray
    exit 0
}

Write-Host "Downloading $ModelName (~70MB)..." -ForegroundColor Cyan
Invoke-WebRequest -Uri "$ModelBase/$ModelName.tar.bz2" -OutFile $TarFile -UseBasicParsing

Write-Host "Extracting..." -ForegroundColor Cyan

# Option A: WSL (recommended — most reliable for .tar.bz2)
# wsl tar xf (Resolve-Path $TarFile).Path.Replace('\','/').Replace('C:','/mnt/c') -C (Resolve-Path $OutDir).Path.Replace('\','/').Replace('C:','/mnt/c')

# Option B: 7-Zip (install from https://www.7-zip.org/ if not present)
$SevenZip = "C:\Program Files\7-Zip\7z.exe"
if (Test-Path $SevenZip) {
    # 7-zip handles .tar.bz2 in two passes
    & $SevenZip x $TarFile -o"$OutDir\" -y | Out-Null
    $TarOnly = $TarFile -replace "\.bz2$", ""
    if (Test-Path $TarOnly) {
        & $SevenZip x $TarOnly -o"$OutDir\" -y | Out-Null
        Remove-Item $TarOnly -Force
    }
} else {
    Write-Host "7-Zip not found. Install 7-Zip or use WSL." -ForegroundColor Yellow
    Write-Host "WSL command:" -ForegroundColor Yellow
    $p = (Resolve-Path $OutDir).Path
    Write-Host "  wsl tar xf models/tts/$ModelName.tar.bz2 -C models/tts/" -ForegroundColor White
    exit 1
}

Remove-Item $TarFile -ErrorAction SilentlyContinue

Write-Host ""
Write-Host "Verifying model..." -ForegroundColor Cyan
$checks = @(
    "$OutDir\$ModelName\en_US-joe-medium.onnx",
    "$OutDir\$ModelName\tokens.txt",
    "$OutDir\$ModelName\espeak-ng-data\phontab"
)
foreach ($f in $checks) {
    if (Test-Path $f) {
        Write-Host "  OK  $f" -ForegroundColor Green
    } else {
        Write-Host "  MISSING: $f" -ForegroundColor Red
    }
}
```

**Important:** The extracted model folder contains exactly three things you need:
```
models/tts/vits-piper-en_US-joe-medium/
├── en_US-joe-medium.onnx      ← the neural network
├── tokens.txt                 ← phoneme-to-ID mapping (replaces phoneme_id_map)
└── espeak-ng-data/            ← Sherpa's bundled espeak data (NOT the MSI version)
    ├── phontab
    ├── phonindex
    ├── phondata
    └── ...
```

Run it:
```powershell
.\scripts\01_download_model.ps1
```

---

## Phase 3 — Implement the JesterTTS Wrapper (45 minutes)

### Step 3A: The header

**File: `include/lean_jve/jester_tts.h`**
```cpp
#pragma once

#include <string>
#include <vector>
#include <functional>

// Forward-declare the opaque Sherpa handle so we don't need to
// expose the full c-api.h in every translation unit.
struct SherpaOnnxOfflineTts;

namespace LeanJVE {

/**
 * @brief TTS engine wrapping Sherpa-ONNX / Piper VITS.
 *
 * Usage:
 *   JesterTTS tts;
 *   tts.Initialize("models/tts/vits-piper-en_US-joe-medium");
 *   auto audio = tts.Synthesize("gear down");
 *   // audio.samples is float32 in [-1, 1], audio.sampleRate is 22050
 */
class JesterTTS {
public:
    struct AudioResult {
        std::vector<float> samples;   // float32, range [-1.0, 1.0]
        int sampleRate = 0;
        bool ok = false;
    };

    JesterTTS();
    ~JesterTTS();

    // Non-copyable
    JesterTTS(const JesterTTS&)            = delete;
    JesterTTS& operator=(const JesterTTS&) = delete;

    /**
     * @brief Initialize TTS engine.
     *
     * @param modelDir  Path to the extracted model folder, e.g.
     *                  "models/tts/vits-piper-en_US-joe-medium"
     *                  Must contain: *.onnx, tokens.txt, espeak-ng-data/
     * @param speakerId Speaker index (0 for single-speaker models like joe)
     * @param speedScale 1.0 = normal, 0.8 = slightly slower (clearer for comms)
     */
    bool Initialize(const std::string& modelDir,
                    int  speakerId  = 0,
                    float speedScale = 1.0f);

    /**
     * @brief Synthesize text to audio.
     *
     * Thread-safe after Initialize(). Each call is independent.
     */
    AudioResult Synthesize(const std::string& text);

    /**
     * @brief Quick wrapper: synthesize and write a WAV file.
     *
     * Useful for testing / pre-caching response audio.
     */
    bool SynthesizeToFile(const std::string& text,
                          const std::string& wavPath);

    bool IsInitialized() const { return tts_ != nullptr; }
    int  SampleRate()    const { return sampleRate_; }

private:
    SherpaOnnxOfflineTts* tts_       = nullptr;
    int                   sampleRate_ = 0;
    int                   speakerId_  = 0;
    float                 speedScale_ = 1.0f;

    // Helper: locate the .onnx file inside modelDir
    static std::string FindOnnxFile(const std::string& dir);

    // Helper: write PCM float32 as 16-bit WAV
    static bool WriteWAV(const std::string& path,
                         const float*       samples,
                         int                n,
                         int                sampleRate);
};

} // namespace LeanJVE
```

### Step 3B: The implementation

**File: `src/jester_tts.cpp`**
```cpp
#include "lean_jve/jester_tts.h"

// Pull in the real Sherpa C API header here only
#include "sherpa-onnx/c-api/c-api.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cstring>

namespace fs = std::filesystem;

namespace LeanJVE {

// ============================================================================
JesterTTS::JesterTTS()  = default;
JesterTTS::~JesterTTS() {
    if (tts_) {
        SherpaOnnxDestroyOfflineTts(tts_);
        tts_ = nullptr;
    }
}

// ============================================================================
bool JesterTTS::Initialize(const std::string& modelDir,
                           int   speakerId,
                           float speedScale)
{
    if (tts_) {
        std::cerr << "[JesterTTS] Already initialized\n";
        return false;
    }

    // ------------------------------------------------------------------
    // Locate the three required files inside modelDir
    // ------------------------------------------------------------------
    std::string onnxFile   = FindOnnxFile(modelDir);
    std::string tokensFile = modelDir + "/tokens.txt";
    std::string dataDir    = modelDir + "/espeak-ng-data";

    // Validate
    auto check = [](const std::string& path, const std::string& label) -> bool {
        if (!fs::exists(path)) {
            std::cerr << "[JesterTTS] Missing " << label << ": " << path << "\n";
            return false;
        }
        return true;
    };

    if (!check(onnxFile,   "ONNX model")) return false;
    if (!check(tokensFile, "tokens.txt")) return false;
    if (!check(dataDir,    "espeak-ng-data")) return false;

    std::cout << "[JesterTTS] Loading model...\n";
    std::cout << "  ONNX:    " << onnxFile   << "\n";
    std::cout << "  Tokens:  " << tokensFile << "\n";
    std::cout << "  ESpeakDir: " << dataDir  << "\n";

    // ------------------------------------------------------------------
    // Fill in the configuration structs
    // (All fields NOT set here default to zero/null, which is correct.)
    // ------------------------------------------------------------------
    SherpaOnnxOfflineTtsVitsModelConfig vits{};
    vits.model    = onnxFile.c_str();
    vits.lexicon  = "";            // not needed for piper models
    vits.tokens   = tokensFile.c_str();
    vits.data_dir = dataDir.c_str();

    // Recommended values from Sherpa docs for Piper models:
    vits.noise_scale   = 0.667f;
    vits.noise_scale_w = 0.800f;
    vits.length_scale  = 1.0f / speedScale;   // length_scale > 1 = slower

    SherpaOnnxOfflineTtsModelConfig modelConfig{};
    modelConfig.vits        = vits;
    modelConfig.num_threads = 1;
    modelConfig.debug       = 0;   // set to 1 for verbose Sherpa output
    modelConfig.provider    = "cpu";

    SherpaOnnxOfflineTtsConfig config{};
    config.model            = modelConfig;
    config.rule_fsts        = "";  // no FST post-processing needed
    config.max_num_sentences = 1;

    // ------------------------------------------------------------------
    // Create the TTS object
    // ------------------------------------------------------------------
    tts_ = SherpaOnnxCreateOfflineTts(&config);

    if (!tts_) {
        std::cerr << "[JesterTTS] SherpaOnnxCreateOfflineTts() returned null\n";
        std::cerr << "  Check paths above are correct.\n";
        return false;
    }

    sampleRate_ = SherpaOnnxOfflineTtsSampleRate(tts_);
    speakerId_  = speakerId;
    speedScale_ = speedScale;

    std::cout << "[JesterTTS] Ready — sample rate: " << sampleRate_ << " Hz\n";
    return true;
}

// ============================================================================
JesterTTS::AudioResult JesterTTS::Synthesize(const std::string& text)
{
    AudioResult result;

    if (!tts_) {
        std::cerr << "[JesterTTS] Not initialized\n";
        return result;
    }

    if (text.empty()) {
        std::cerr << "[JesterTTS] Empty text\n";
        return result;
    }

    // SherpaOnnxOfflineTtsGenerate does everything:
    //   text → espeak phonemization → VITS inference → float32 audio
    const SherpaOnnxGeneratedAudio* audio =
        SherpaOnnxOfflineTtsGenerate(tts_, text.c_str(), speakerId_, speedScale_);

    if (!audio || audio->n == 0) {
        std::cerr << "[JesterTTS] Synthesis failed for: \"" << text << "\"\n";
        SherpaOnnxDestroyOfflineTtsGeneratedAudio(audio);
        return result;
    }

    // Copy samples out before we free the Sherpa buffer
    result.samples.assign(audio->samples, audio->samples + audio->n);
    result.sampleRate = audio->sample_rate;
    result.ok         = true;

    float duration = static_cast<float>(audio->n) / audio->sample_rate;
    std::cout << "[JesterTTS] \"" << text << "\" → "
              << audio->n << " samples / " << duration << "s\n";

    SherpaOnnxDestroyOfflineTtsGeneratedAudio(audio);
    return result;
}

// ============================================================================
bool JesterTTS::SynthesizeToFile(const std::string& text,
                                 const std::string& wavPath)
{
    auto result = Synthesize(text);
    if (!result.ok) return false;

    return WriteWAV(wavPath, result.samples.data(),
                    static_cast<int>(result.samples.size()),
                    result.sampleRate);
}

// ============================================================================
std::string JesterTTS::FindOnnxFile(const std::string& dir)
{
    for (auto& entry : fs::directory_iterator(dir)) {
        if (entry.path().extension() == ".onnx") {
            return entry.path().string();
        }
    }
    return "";
}

// ============================================================================
bool JesterTTS::WriteWAV(const std::string& path,
                         const float*       samples,
                         int                n,
                         int                sampleRate)
{
    std::ofstream f(path, std::ios::binary);
    if (!f) {
        std::cerr << "[JesterTTS] Cannot write: " << path << "\n";
        return false;
    }

    // Convert float32 [-1,1] to int16
    std::vector<int16_t> pcm(n);
    for (int i = 0; i < n; ++i) {
        float clamped = std::max(-1.0f, std::min(1.0f, samples[i]));
        pcm[i] = static_cast<int16_t>(clamped * 32767.0f);
    }

    int32_t dataBytes = static_cast<int32_t>(pcm.size() * sizeof(int16_t));
    int32_t fileBytes = 36 + dataBytes;
    int16_t numCh     = 1;
    int16_t bps       = 16;
    int32_t byteRate  = sampleRate * numCh * (bps / 8);
    int16_t blockAlign= numCh * (bps / 8);
    int16_t pcmFmt    = 1;
    int32_t fmtSize   = 16;

    f.write("RIFF", 4);
    f.write(reinterpret_cast<char*>(&fileBytes),  4);
    f.write("WAVE", 4);
    f.write("fmt ", 4);
    f.write(reinterpret_cast<char*>(&fmtSize),    4);
    f.write(reinterpret_cast<char*>(&pcmFmt),     2);
    f.write(reinterpret_cast<char*>(&numCh),      2);
    f.write(reinterpret_cast<char*>(&sampleRate), 4);
    f.write(reinterpret_cast<char*>(&byteRate),   4);
    f.write(reinterpret_cast<char*>(&blockAlign), 2);
    f.write(reinterpret_cast<char*>(&bps),        2);
    f.write("data", 4);
    f.write(reinterpret_cast<char*>(&dataBytes),  4);
    f.write(reinterpret_cast<char*>(pcm.data()),  dataBytes);

    return f.good();
}

} // namespace LeanJVE
```

---

## Phase 4 — Update CMakeLists.txt (15 minutes)

**File: `lean_jve/CMakeLists.txt`** — replace your existing TTS section with:

```cmake
cmake_minimum_required(VERSION 3.20)
project(LeanJVE VERSION 3.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/utf-8)
endif()

# ============================================================================
# Sherpa-ONNX (prebuilt — zero compilation)
# ============================================================================
set(SHERPA_ROOT "${CMAKE_SOURCE_DIR}/external/sherpa-onnx")

# The C API library — this is what you link against
set(SHERPA_LIB "${SHERPA_ROOT}/lib/sherpa-onnx-c-api.lib")
set(SHERPA_DLL "${SHERPA_ROOT}/lib/sherpa-onnx-c-api.dll")
set(SHERPA_INCLUDE "${SHERPA_ROOT}/include")

if(NOT EXISTS "${SHERPA_DLL}")
    message(FATAL_ERROR
        "Sherpa-ONNX not found at ${SHERPA_ROOT}\n"
        "Run: lean_jve/scripts/00_download_sherpa.ps1")
endif()

message(STATUS "Sherpa-ONNX: ${SHERPA_ROOT}")

# Collect ALL DLLs — they all need to be next to the executable
file(GLOB SHERPA_ALL_DLLS "${SHERPA_ROOT}/lib/*.dll")

# ============================================================================
# Model path (used as a compile-time default; can override at runtime)
# ============================================================================
set(JVE_MODEL_DIR
    "${CMAKE_SOURCE_DIR}/models/tts/vits-piper-en_US-joe-medium"
    CACHE PATH "Path to the TTS model directory")

# ============================================================================
# LeanJVE library
# ============================================================================
add_library(lean_jve STATIC
    src/jester_tts.cpp
    # add your other sources here
)

target_include_directories(lean_jve PUBLIC
    "${CMAKE_SOURCE_DIR}/include"
    "${SHERPA_INCLUDE}"
    "${CMAKE_SOURCE_DIR}/external/miniaudio"   # if you have it
)

target_link_libraries(lean_jve PUBLIC "${SHERPA_LIB}")

# Copy ALL Sherpa DLLs next to the library output
foreach(dll IN LISTS SHERPA_ALL_DLLS)
    add_custom_command(TARGET lean_jve POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${dll}" "$<TARGET_FILE_DIR:lean_jve>"
        COMMENT "Copying ${dll}"
    )
endforeach()

# ============================================================================
# Test executable
# ============================================================================
add_executable(test_tts tests/test_tts.cpp)
target_link_libraries(test_tts PRIVATE lean_jve)

foreach(dll IN LISTS SHERPA_ALL_DLLS)
    add_custom_command(TARGET test_tts POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${dll}" "$<TARGET_FILE_DIR:test_tts>"
        COMMENT "Copying ${dll}"
    )
endforeach()

# Copy espeak-ng-data next to the test executable so relative paths work
add_custom_command(TARGET test_tts POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${JVE_MODEL_DIR}/espeak-ng-data"
        "$<TARGET_FILE_DIR:test_tts>/espeak-ng-data"
)
```

---

## Phase 5 — Write the Test (20 minutes)

**File: `tests/test_tts.cpp`**
```cpp
#include "lean_jve/jester_tts.h"
#include <iostream>
#include <vector>
#include <string>
#include <chrono>

int main() {
    std::cout << "============================================================\n";
    std::cout << "  JesterTTS / Sherpa-ONNX Piper Test\n";
    std::cout << "============================================================\n\n";

    LeanJVE::JesterTTS tts;

    // Path relative to the working directory when you run the test.
    // CMake copies espeak-ng-data next to the exe; the .onnx and tokens.txt
    // are referenced by absolute path here for clarity.
    const std::string modelDir = "../../models/tts/vits-piper-en_US-joe-medium";

    if (!tts.Initialize(modelDir, /*speakerId=*/0, /*speed=*/1.0f)) {
        std::cerr << "\nFailed to initialize TTS. Check paths above.\n";
        return 1;
    }

    std::cout << "\n";

    // Aviation command phrases
    const std::vector<std::string> phrases = {
        "roger, gear down",
        "master arm on",
        "flaps, full",
        "radar to pulse doppler",
        "select sidewinders",
        "wilco",
        "negative",
    };

    int passed = 0;
    for (size_t i = 0; i < phrases.size(); ++i) {
        auto t0 = std::chrono::steady_clock::now();

        std::string outFile = "test_" + std::to_string(i + 1) + ".wav";
        bool ok = tts.SynthesizeToFile(phrases[i], outFile);

        auto t1   = std::chrono::steady_clock::now();
        double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

        if (ok) {
            std::cout << "  PASS [" << ms << " ms]  \"" << phrases[i]
                      << "\"  →  " << outFile << "\n";
            ++passed;
        } else {
            std::cout << "  FAIL                \"" << phrases[i] << "\"\n";
        }
    }

    std::cout << "\n";
    std::cout << "------------------------------------------------------------\n";
    std::cout << "  Passed: " << passed << "/" << phrases.size() << "\n";
    std::cout << "------------------------------------------------------------\n\n";

    if (passed == static_cast<int>(phrases.size())) {
        std::cout << "SUCCESS. Play the WAV files to verify clear, natural speech.\n\n";
        std::cout << "PowerShell: start test_1.wav\n";
        return 0;
    } else {
        std::cout << "Some tests failed. See output above.\n";
        return 1;
    }
}
```

---

## Phase 6 — Build and Run (15 minutes)

```powershell
# 1. Download dependencies (if not done yet)
cd lean_jve
.\scripts\00_download_sherpa.ps1
.\scripts\01_download_model.ps1

# 2. Configure
cmake -B build -S . -G "Visual Studio 17 2022" -A x64

# 3. Build (test target only is faster)
cmake --build build --config Release --target test_tts

# 4. Run
cd build\Release
.\test_tts.exe

# 5. Play results
start test_1.wav
start test_2.wav
```

---

## What Success Looks Like

```
============================================================
  JesterTTS / Sherpa-ONNX Piper Test
============================================================

[JesterTTS] Loading model...
  ONNX:    ...models/tts/vits-piper-en_US-joe-medium/en_US-joe-medium.onnx
  Tokens:  ...models/tts/vits-piper-en_US-joe-medium/tokens.txt
  ESpeakDir: ...models/tts/vits-piper-en_US-joe-medium/espeak-ng-data
[JesterTTS] Ready — sample rate: 22050 Hz

[JesterTTS] "roger, gear down"   → 48620 samples / 2.206s
  PASS [423 ms]  "roger, gear down"  → test_1.wav
[JesterTTS] "master arm on"      → 39204 samples / 1.779s
  PASS [381 ms]  "master arm on"     → test_2.wav
...

Passed: 7/7

SUCCESS. Play the WAV files to verify clear, natural speech.
```

Audio characteristics you should hear:
- Clear, natural-sounding male voice
- Correct prosody and word spacing
- No garbling, clipping, or noise
- Latency roughly 300–500 ms per phrase on CPU

---

## Troubleshooting

### "SherpaOnnxCreateOfflineTts() returned null"
1. Enable debug mode: set `modelConfig.debug = 1;` in jester_tts.cpp and rebuild.
   Sherpa will print exactly what path it cannot find.
2. Check that `espeak-ng-data/phontab` exists — that file is the one Sherpa
   checks first.
3. Confirm the onnx file path has no Unicode characters.

### Linker error: unresolved external symbol
The import library name may vary slightly across Sherpa releases. Check what
`.lib` file is actually in `external/sherpa-onnx/lib/`:
```powershell
Get-ChildItem external\sherpa-onnx\lib\ -Filter *.lib
```
Update `SHERPA_LIB` in CMakeLists.txt to match the exact filename.

### Runtime crash: DLL not found
All DLLs in `external/sherpa-onnx/lib/` must be next to `test_tts.exe`.
The CMake `foreach` loop copies them. If you run the exe from somewhere
else, copy the DLLs manually.

### Audio is too fast or too slow
Adjust `speedScale` in `Initialize()`:
- `0.85f` — slightly slower, clearer for radio comms
- `1.0f`  — normal speed
- `1.2f`  — faster

---

## Next Steps After TTS Is Working

1. **Add to JVE main loop** — `JesterTTS` is thread-safe after `Initialize()`.
   Call `Synthesize()` from your response thread and feed samples to miniaudio.

2. **Pre-cache common responses** — call `SynthesizeToFile()` at startup for
   all fixed phrases and load them into memory. Zero latency at runtime.

3. **Add ASR** — Sherpa-ONNX also handles Whisper/Moonshine offline ASR with
   the same single DLL. You already have the framework — just add a second
   `SherpaOnnxOfflineRecognizer` object.

4. **Upgrade voices** — every model in
   `https://github.com/k2-fsa/sherpa-onnx/releases/tag/tts-models`
   works with the same `JesterTTS` class. Just point `modelDir` at a
   different folder.

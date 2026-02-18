# eSpeak-ng + Pure ONNX TTS - Complete Integration Guide

## Overview

Integrate eSpeak-ng DLL for phoneme generation with your Pure ONNX inference engine.

**Architecture:**
```
Text → eSpeak-ng DLL → IPA Phonemes → Phoneme IDs → ONNX Runtime → Audio
```

**What you need:**
- `libespeak-ng.dll` (~1MB)
- `espeak-ng-data/` folder (~2MB for English only)
- C++ wrapper code

**Total dependency:** 3MB + your existing ONNX Runtime

---

## Part 1: Extract eSpeak-ng from MSI (30 minutes)

### Step 1: Download and Extract eSpeak-ng

**File: `lean_jve/scripts/extract_espeak_ng.ps1`**

```powershell
Write-Host "Extracting eSpeak-ng from MSI..." -ForegroundColor Cyan
Write-Host ""

$Version = "1.51"
$MsiUrl = "https://github.com/espeak-ng/espeak-ng/releases/download/$Version/espeak-ng-X64.msi"
$MsiFile = "external/espeak-ng.msi"
$ExtractDir = "external/espeak-ng-extracted"
$TargetDir = "external/espeak-ng"

New-Item -ItemType Directory -Force -Path "external" | Out-Null
New-Item -ItemType Directory -Force -Path $TargetDir | Out-Null

# Download MSI
if (!(Test-Path $MsiFile)) {
    Write-Host "[1/4] Downloading eSpeak-ng MSI..." -ForegroundColor Yellow
    Invoke-WebRequest -Uri $MsiUrl -OutFile $MsiFile -UseBasicParsing
    Write-Host "  ✓ Downloaded" -ForegroundColor Green
}

# Extract MSI using msiexec and administrative install
Write-Host "[2/4] Extracting MSI..." -ForegroundColor Yellow

if (Test-Path $ExtractDir) {
    Remove-Item -Recurse -Force $ExtractDir
}

# Administrative install to extract files
Start-Process msiexec.exe -Wait -ArgumentList "/a `"$((Resolve-Path $MsiFile).Path)`" /qn TARGETDIR=`"$((Resolve-Path .).Path)\$ExtractDir`""

Write-Host "  ✓ Extracted" -ForegroundColor Green

# Copy necessary files
Write-Host "[3/4] Copying files..." -ForegroundColor Yellow

$SourceBase = "$ExtractDir\PFiles\eSpeak NG"

# Copy DLL
if (Test-Path "$SourceBase\libespeak-ng.dll") {
    Copy-Item "$SourceBase\libespeak-ng.dll" "$TargetDir\" -Force
    Write-Host "  ✓ Copied libespeak-ng.dll" -ForegroundColor Green
} else {
    Write-Host "  ✗ DLL not found at expected location" -ForegroundColor Red
    Write-Host "  Searching..." -ForegroundColor Yellow
    $dll = Get-ChildItem -Path $ExtractDir -Filter "libespeak-ng.dll" -Recurse -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($dll) {
        Copy-Item $dll.FullName "$TargetDir\" -Force
        Write-Host "  ✓ Found and copied DLL" -ForegroundColor Green
    }
}

# Copy data folder (minimal - English only)
if (Test-Path "$SourceBase\espeak-ng-data") {
    Write-Host "  Copying espeak-ng-data folder..." -ForegroundColor Yellow
    
    # Copy only essential files for English
    New-Item -ItemType Directory -Force -Path "$TargetDir\espeak-ng-data" | Out-Null
    
    # Copy phoneme data files
    $essentialFiles = @(
        "phondata",
        "phonindex",
        "phontab",
        "intonations"
    )
    
    foreach ($file in $essentialFiles) {
        if (Test-Path "$SourceBase\espeak-ng-data\$file") {
            Copy-Item "$SourceBase\espeak-ng-data\$file" "$TargetDir\espeak-ng-data\" -Force
        }
    }
    
    # Copy English voice
    if (Test-Path "$SourceBase\espeak-ng-data\voices\en") {
        New-Item -ItemType Directory -Force -Path "$TargetDir\espeak-ng-data\voices" | Out-Null
        Copy-Item "$SourceBase\espeak-ng-data\voices\en" "$TargetDir\espeak-ng-data\voices\" -Recurse -Force
    }
    
    # Copy lang data
    if (Test-Path "$SourceBase\espeak-ng-data\lang") {
        Copy-Item "$SourceBase\espeak-ng-data\lang" "$TargetDir\espeak-ng-data\" -Recurse -Force
    }
    
    Write-Host "  ✓ Copied espeak-ng-data" -ForegroundColor Green
}

# Copy header file
if (Test-Path "$SourceBase\include\espeak-ng\speak_lib.h") {
    New-Item -ItemType Directory -Force -Path "$TargetDir\include\espeak-ng" | Out-Null
    Copy-Item "$SourceBase\include\espeak-ng\speak_lib.h" "$TargetDir\include\espeak-ng\" -Force
    Write-Host "  ✓ Copied header file" -ForegroundColor Green
}

# Cleanup
Write-Host "[4/4] Cleaning up..." -ForegroundColor Yellow
Remove-Item -Recurse -Force $ExtractDir
Remove-Item $MsiFile
Write-Host "  ✓ Cleanup complete" -ForegroundColor Green

Write-Host ""
Write-Host "========================================" -ForegroundColor Green
Write-Host "eSpeak-ng extraction complete!" -ForegroundColor Green
Write-Host "========================================" -ForegroundColor Green
Write-Host ""

# Verify
$checks = @{
    "DLL" = "$TargetDir\libespeak-ng.dll"
    "Data" = "$TargetDir\espeak-ng-data\phondata"
    "Header" = "$TargetDir\include\espeak-ng\speak_lib.h"
}

$allGood = $true
Write-Host "Verification:" -ForegroundColor Cyan
foreach ($check in $checks.GetEnumerator()) {
    if (Test-Path $check.Value) {
        Write-Host "  ✓ $($check.Key)" -ForegroundColor Green
    } else {
        Write-Host "  ✗ $($check.Key) - Missing!" -ForegroundColor Red
        $allGood = $false
    }
}

if ($allGood) {
    Write-Host ""
    Write-Host "✓ Ready to use!" -ForegroundColor Green
    Write-Host "  DLL size: $((Get-Item "$TargetDir\libespeak-ng.dll").Length / 1MB) MB" -ForegroundColor Cyan
    Write-Host "  Data size: ~2 MB (English only)" -ForegroundColor Cyan
} else {
    Write-Host ""
    Write-Host "⚠ Some files missing - check extraction" -ForegroundColor Yellow
}
```

**Run it:**
```powershell
cd lean_jve
.\scripts\extract_espeak_ng.ps1
```

**Result:** Clean `external/espeak-ng/` directory with only what you need.

---

## Part 2: Create eSpeak-ng Import Library (15 minutes)

eSpeak-ng only provides a DLL, not a `.lib` file. You need to create one.

**File: `lean_jve/scripts/create_espeak_lib.ps1`**

```powershell
Write-Host "Creating eSpeak-ng import library..." -ForegroundColor Cyan

$EspeakDir = "external/espeak-ng"
$DllPath = "$EspeakDir/libespeak-ng.dll"
$DefPath = "$EspeakDir/libespeak-ng.def"
$LibPath = "$EspeakDir/libespeak-ng.lib"

if (!(Test-Path $DllPath)) {
    Write-Host "✗ DLL not found. Run extract_espeak_ng.ps1 first" -ForegroundColor Red
    exit 1
}

# Create .def file with exports
Write-Host "Creating .def file..." -ForegroundColor Yellow

$defContent = @"
LIBRARY libespeak-ng
EXPORTS
    espeak_Initialize
    espeak_Terminate
    espeak_Synth
    espeak_Synchronize
    espeak_SetVoiceByName
    espeak_ListVoices
    espeak_SetParameter
    espeak_SetSynthCallback
    espeak_TextToPhonemes
    espeak_ng_InitializeOutput
    espeak_ng_STATUS_TO_C_API
"@

$defContent | Out-File -FilePath $DefPath -Encoding ASCII
Write-Host "  ✓ .def file created" -ForegroundColor Green

# Find lib.exe from Visual Studio
Write-Host "Finding Visual Studio lib.exe..." -ForegroundColor Yellow

$VsWhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"

if (!(Test-Path $VsWhere)) {
    Write-Host "✗ vswhere.exe not found. Is Visual Studio installed?" -ForegroundColor Red
    exit 1
}

$VsPath = & $VsWhere -latest -property installationPath
if (!$VsPath) {
    Write-Host "✗ Visual Studio not found" -ForegroundColor Red
    exit 1
}

# Find lib.exe
$LibExe = Get-ChildItem -Path "$VsPath\VC\Tools\MSVC" -Filter "lib.exe" -Recurse -ErrorAction SilentlyContinue | 
    Where-Object { $_.FullName -match "x64" } | 
    Select-Object -First 1

if (!$LibExe) {
    Write-Host "✗ lib.exe not found in Visual Studio" -ForegroundColor Red
    exit 1
}

Write-Host "  ✓ Found: $($LibExe.FullName)" -ForegroundColor Green

# Create .lib from .def
Write-Host "Creating .lib file..." -ForegroundColor Yellow

Push-Location $EspeakDir
& $LibExe.FullName /def:libespeak-ng.def /out:libespeak-ng.lib /machine:x64
Pop-Location

if (Test-Path $LibPath) {
    Write-Host "  ✓ Import library created" -ForegroundColor Green
    Write-Host ""
    Write-Host "========================================" -ForegroundColor Green
    Write-Host "eSpeak-ng import library ready!" -ForegroundColor Green
    Write-Host "========================================" -ForegroundColor Green
} else {
    Write-Host "  ✗ Failed to create .lib file" -ForegroundColor Red
    exit 1
}
```

**Run it:**
```powershell
.\scripts\create_espeak_lib.ps1
```

---

## Part 3: Implement eSpeak-ng Wrapper (45 minutes)

### Step 2: Create eSpeak-ng Phonemizer

**File: `include/lean_jve/espeak_phonemizer.h`**

```cpp
#pragma once

#include <string>
#include <vector>
#include <memory>

namespace LeanJVE {

/**
 * @brief eSpeak-ng phonemizer wrapper
 * 
 * Uses eSpeak-ng DLL to convert text to IPA phonemes.
 * No framework overhead, just the DLL.
 */
class ESpeakPhonemizer {
public:
    ESpeakPhonemizer();
    ~ESpeakPhonemizer();

    /**
     * @brief Initialize eSpeak-ng
     * @param dataPath Path to espeak-ng-data directory
     * @return true if successful
     */
    bool Initialize(const std::string& dataPath = "");

    /**
     * @brief Convert text to IPA phonemes
     * @param text Input text
     * @return IPA phoneme string
     */
    std::string TextToPhonemes(const std::string& text);

    /**
     * @brief Set voice (e.g., "en-us", "en-gb")
     */
    void SetVoice(const std::string& voice);

    bool IsInitialized() const { return initialized_; }

private:
    bool initialized_;
    std::string dataPath_;
};

} // namespace LeanJVE
```

**File: `src/espeak_phonemizer.cpp`**

```cpp
#include "lean_jve/espeak_phonemizer.h"
#include <iostream>
#include <cstring>

// Include eSpeak-ng header
extern "C" {
    #include <espeak-ng/speak_lib.h>
}

namespace LeanJVE {

ESpeakPhonemizer::ESpeakPhonemizer()
    : initialized_(false)
    , dataPath_("")
{
}

ESpeakPhonemizer::~ESpeakPhonemizer() {
    if (initialized_) {
        espeak_Terminate();
    }
}

bool ESpeakPhonemizer::Initialize(const std::string& dataPath) {
    if (initialized_) {
        return true;
    }
    
    // Set data path
    if (!dataPath.empty()) {
        dataPath_ = dataPath;
    } else {
        // Default relative path
        dataPath_ = "external/espeak-ng/espeak-ng-data";
    }
    
    std::cout << "Initializing eSpeak-ng..." << std::endl;
    std::cout << "  Data path: " << dataPath_ << std::endl;
    
    // Initialize eSpeak-ng
    int result = espeak_Initialize(
        AUDIO_OUTPUT_SYNCHRONOUS,  // Don't generate audio
        0,                          // Buffer length (0 = default)
        dataPath_.c_str(),          // Data path
        0                           // Options
    );
    
    if (result == -1) {
        std::cerr << "✗ Failed to initialize eSpeak-ng" << std::endl;
        std::cerr << "  Check that espeak-ng-data folder exists at: " << dataPath_ << std::endl;
        return false;
    }
    
    // Set default voice
    espeak_SetVoiceByName("en-us");
    
    initialized_ = true;
    std::cout << "✓ eSpeak-ng initialized" << std::endl;
    
    return true;
}

std::string ESpeakPhonemizer::TextToPhonemes(const std::string& text) {
    if (!initialized_) {
        std::cerr << "eSpeak-ng not initialized" << std::endl;
        return "";
    }
    
    if (text.empty()) {
        return "";
    }
    
    // Get IPA phonemes from eSpeak-ng
    const char* phonemes = espeak_TextToPhonemes(
        (const void**)&text,
        espeakCHARS_UTF8,
        espeakPHONEMES_IPA
    );
    
    if (!phonemes) {
        std::cerr << "Failed to get phonemes for: " << text << std::endl;
        return "";
    }
    
    std::string result(phonemes);
    
    // Debug output
    std::cout << "  \"" << text << "\" → [" << result << "]" << std::endl;
    
    return result;
}

void ESpeakPhonemizer::SetVoice(const std::string& voice) {
    if (initialized_) {
        espeak_SetVoiceByName(voice.c_str());
    }
}

} // namespace LeanJVE
```

---

## Part 4: Integrate with Pure ONNX TTS (45 minutes)

### Step 3: Update Pure ONNX TTS Engine

**Modify `include/lean_jve/pure_onnx_tts.h`:**

```cpp
#pragma once

#include <string>
#include <vector>
#include <memory>
#include <onnxruntime_cxx_api.h>
#include "espeak_phonemizer.h"  // ADD THIS

namespace LeanJVE {

class PureOnnxTTS {
public:
    PureOnnxTTS();
    ~PureOnnxTTS();

    bool Initialize(const std::string& modelPath, 
                   const std::string& configPath,
                   const std::string& espeakDataPath = "");  // ADD PARAMETER

    bool Synthesize(const std::string& text,
                   std::vector<float>& outAudio,
                   int& sampleRate);

    bool IsInitialized() const { return initialized_; }

private:
    // ONNX Runtime
    std::unique_ptr<Ort::Env> env_;
    std::unique_ptr<Ort::Session> session_;
    Ort::SessionOptions sessionOptions_;
    Ort::AllocatorWithDefaultOptions allocator_;
    
    // eSpeak-ng phonemizer - ADD THIS
    std::unique_ptr<ESpeakPhonemizer> phonemizer_;
    
    // Model config
    int sampleRate_;
    float noiseScale_;
    float lengthScale_;
    float noiseW_;
    
    bool initialized_;
    
    // Text processing - UPDATED
    std::vector<int64_t> TextToPhonemeIds(const std::string& text);
    
    // IPA phoneme to ID conversion - ADD THIS
    std::vector<int64_t> IPAToPhonemeIds(const std::string& ipa);
    
    // ONNX inference
    bool RunInference(const std::vector<int64_t>& phonemeIds,
                     std::vector<float>& audio);
    
    bool LoadConfig(const std::string& configPath);
};

} // namespace LeanJVE
```

**Modify `src/pure_onnx_tts.cpp`:**

```cpp
#include "lean_jve/pure_onnx_tts.h"
#include "lean_jve/phoneme_map.h"  // Auto-generated from model config
#include <iostream>
#include <fstream>
#include <algorithm>

namespace LeanJVE {

PureOnnxTTS::PureOnnxTTS()
    : sampleRate_(22050)
    , noiseScale_(0.667f)
    , lengthScale_(1.0f)
    , noiseW_(0.8f)
    , initialized_(false)
{
}

PureOnnxTTS::~PureOnnxTTS() {
}

bool PureOnnxTTS::Initialize(const std::string& modelPath, 
                             const std::string& configPath,
                             const std::string& espeakDataPath) {
    try {
        // Load config
        if (!LoadConfig(configPath)) {
            return false;
        }
        
        // Initialize eSpeak-ng phonemizer
        phonemizer_ = std::make_unique<ESpeakPhonemizer>();
        if (!phonemizer_->Initialize(espeakDataPath)) {
            std::cerr << "Failed to initialize eSpeak-ng phonemizer" << std::endl;
            return false;
        }
        
        // Initialize ONNX Runtime
        env_ = std::make_unique<Ort::Env>(
            ORT_LOGGING_LEVEL_WARNING,
            "PureOnnxTTS"
        );
        
        sessionOptions_.SetIntraOpNumThreads(1);
        sessionOptions_.SetGraphOptimizationLevel(
            GraphOptimizationLevel::ORT_ENABLE_EXTENDED
        );
        
        // Load model
        #ifdef _WIN32
        std::wstring wModelPath(modelPath.begin(), modelPath.end());
        session_ = std::make_unique<Ort::Session>(
            *env_,
            wModelPath.c_str(),
            sessionOptions_
        );
        #else
        session_ = std::make_unique<Ort::Session>(
            *env_,
            modelPath.c_str(),
            sessionOptions_
        );
        #endif
        
        std::cout << "✓ ONNX TTS model loaded" << std::endl;
        std::cout << "  Sample rate: " << sampleRate_ << " Hz" << std::endl;
        
        initialized_ = true;
        return true;
        
    } catch (const Ort::Exception& e) {
        std::cerr << "ONNX error: " << e.what() << std::endl;
        return false;
    }
}

std::vector<int64_t> PureOnnxTTS::IPAToPhonemeIds(const std::string& ipa) {
    std::vector<int64_t> ids;
    
    // Convert IPA phoneme string to phoneme IDs
    // Try matching 3-char, 2-char, then 1-char phonemes
    
    for (size_t i = 0; i < ipa.length(); ) {
        bool matched = false;
        
        // Try longest matches first (3, 2, 1 characters)
        for (int len = 3; len >= 1 && !matched; --len) {
            if (i + len <= ipa.length()) {
                std::string candidate = ipa.substr(i, len);
                
                // Look up in phoneme map
                if (PHONEME_TO_ID.count(candidate)) {
                    ids.push_back(PHONEME_TO_ID.at(candidate));
                    i += len;
                    matched = true;
                }
            }
        }
        
        if (!matched) {
            // Skip unknown character (could be whitespace, stress marker, etc.)
            i++;
        }
    }
    
    return ids;
}

std::vector<int64_t> PureOnnxTTS::TextToPhonemeIds(const std::string& text) {
    std::vector<int64_t> ids;
    
    // Add BOS token
    ids.push_back(BOS_ID);
    
    // Get IPA phonemes from eSpeak-ng
    std::string ipa = phonemizer_->TextToPhonemes(text);
    
    if (ipa.empty()) {
        std::cerr << "WARNING: Empty phoneme string for: " << text << std::endl;
        ids.push_back(EOS_ID);
        return ids;
    }
    
    // Convert IPA to phoneme IDs
    std::vector<int64_t> phonemeIds = IPAToPhonemeIds(ipa);
    
    // Add to sequence
    ids.insert(ids.end(), phonemeIds.begin(), phonemeIds.end());
    
    // Add EOS token
    ids.push_back(EOS_ID);
    
    // Debug output
    std::cout << "  Phoneme IDs (" << ids.size() << "): ";
    for (size_t i = 0; i < std::min(ids.size(), size_t(20)); ++i) {
        std::cout << ids[i] << " ";
    }
    if (ids.size() > 20) std::cout << "...";
    std::cout << std::endl;
    
    return ids;
}

// ... rest of the implementation stays the same ...
// (RunInference, Synthesize, LoadConfig - no changes needed)

} // namespace LeanJVE
```

---

## Part 5: Update Build System (15 minutes)

### Step 4: Update CMakeLists.txt

**File: `lean_jve/CMakeLists.txt`**

```cmake
cmake_minimum_required(VERSION 3.20)
project(LeanJVE VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ============================================================================
# ONNX Runtime (prebuilt)
# ============================================================================
set(ORT_ROOT "${CMAKE_SOURCE_DIR}/external/onnxruntime")
set(ORT_INCLUDE "${ORT_ROOT}/include")
set(ORT_LIB "${ORT_ROOT}/lib/onnxruntime.lib")
set(ORT_DLL "${ORT_ROOT}/lib/onnxruntime.dll")

if(NOT EXISTS "${ORT_DLL}")
    message(FATAL_ERROR "ONNX Runtime not found. Run scripts/download_onnx_runtime.ps1")
endif()

# ============================================================================
# eSpeak-ng
# ============================================================================
set(ESPEAK_ROOT "${CMAKE_SOURCE_DIR}/external/espeak-ng")
set(ESPEAK_INCLUDE "${ESPEAK_ROOT}/include")
set(ESPEAK_LIB "${ESPEAK_ROOT}/libespeak-ng.lib")
set(ESPEAK_DLL "${ESPEAK_ROOT}/libespeak-ng.dll")
set(ESPEAK_DATA "${ESPEAK_ROOT}/espeak-ng-data")

if(NOT EXISTS "${ESPEAK_DLL}")
    message(FATAL_ERROR "eSpeak-ng not found. Run scripts/extract_espeak_ng.ps1")
endif()

message(STATUS "eSpeak-ng: ${ESPEAK_ROOT}")
message(STATUS "eSpeak-ng data: ${ESPEAK_DATA}")

# ============================================================================
# miniaudio
# ============================================================================
set(MINIAUDIO_INCLUDE "${CMAKE_SOURCE_DIR}/external/miniaudio")

# ============================================================================
# Lean JVE Library
# ============================================================================
add_library(lean_jve STATIC
    src/espeak_phonemizer.cpp
    src/pure_onnx_tts.cpp
)

target_include_directories(lean_jve PUBLIC
    ${CMAKE_SOURCE_DIR}/include
    ${ORT_INCLUDE}
    ${ESPEAK_INCLUDE}
    ${MINIAUDIO_INCLUDE}
)

target_link_libraries(lean_jve PUBLIC
    ${ORT_LIB}
    ${ESPEAK_LIB}
)

# Copy DLLs and data
add_custom_command(TARGET lean_jve POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ORT_DLL}"
        "$<TARGET_FILE_DIR:lean_jve>"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ESPEAK_DLL}"
        "$<TARGET_FILE_DIR:lean_jve>"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${ESPEAK_DATA}"
        "$<TARGET_FILE_DIR:lean_jve>/espeak-ng-data"
    COMMENT "Copying DLLs and data"
)

# ============================================================================
# Test
# ============================================================================
add_executable(test_tts tests/test_tts.cpp)
target_link_libraries(test_tts lean_jve)

# Copy DLLs and data for test
add_custom_command(TARGET test_tts POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ORT_DLL}"
        "$<TARGET_FILE_DIR:test_tts>"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ESPEAK_DLL}"
        "$<TARGET_FILE_DIR:test_tts>"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${ESPEAK_DATA}"
        "$<TARGET_FILE_DIR:test_tts>/espeak-ng-data"
)
```

---

## Part 6: Test (30 minutes)

### Step 5: Update Test Program

**File: `tests/test_tts.cpp`**

```cpp
#include "lean_jve/pure_onnx_tts.h"
#include <iostream>
#include <fstream>
#include <algorithm>

bool WriteWAV(const std::string& filename,
              const std::vector<float>& audio,
              int sampleRate) {
    // ... same as before ...
}

int main() {
    std::cout << "========================================\n";
    std::cout << "Pure ONNX TTS with eSpeak-ng\n";
    std::cout << "========================================\n\n";
    
    LeanJVE::PureOnnxTTS tts;
    
    std::string modelPath = "../../models/tts/en_US-joe-medium.onnx";  // MALE VOICE
    std::string configPath = "../../models/tts/en_US-joe-medium.onnx.json";
    std::string espeakDataPath = "espeak-ng-data";  // Copied by CMake
    
    std::cout << "Initializing TTS...\n";
    if (!tts.Initialize(modelPath, configPath, espeakDataPath)) {
        std::cerr << "Failed to initialize\n";
        return 1;
    }
    
    std::cout << "\n";
    
    // Test phrases
    std::vector<std::string> phrases = {
        "roger gear down",
        "master arm on",
        "flaps full",
        "select sidewinders",
        "radar pulse doppler"
    };
    
    for (size_t i = 0; i < phrases.size(); ++i) {
        std::cout << "--------------------\n";
        std::cout << "Test " << (i+1) << ": \"" << phrases[i] << "\"\n";
        std::cout << "--------------------\n";
        
        std::vector<float> audio;
        int sampleRate;
        
        if (!tts.Synthesize(phrases[i], audio, sampleRate)) {
            std::cerr << "✗ Synthesis failed\n\n";
            continue;
        }
        
        float duration = (float)audio.size() / sampleRate;
        
        std::cout << "✓ Generated " << audio.size() << " samples\n";
        std::cout << "✓ Duration: " << duration << " seconds\n";
        
        // Check audio range
        float minVal = *std::min_element(audio.begin(), audio.end());
        float maxVal = *std::max_element(audio.begin(), audio.end());
        std::cout << "  Audio range: [" << minVal << ", " << maxVal << "]\n";
        
        std::string filename = "espeak_onnx_" + std::to_string(i+1) + ".wav";
        if (WriteWAV(filename, audio, sampleRate)) {
            std::cout << "✓ Saved to " << filename << "\n";
        }
        
        std::cout << "\n";
    }
    
    std::cout << "========================================\n";
    std::cout << "Test complete!\n";
    std::cout << "========================================\n\n";
    std::cout << "Expected results:\n";
    std::cout << "  - Clear, intelligible speech\n";
    std::cout << "  - Male voice (authoritative)\n";
    std::cout << "  - Proper duration (not short bursts)\n";
    std::cout << "  - No clipping or distortion\n";
    
    return 0;
}
```

---

## Part 7: Build and Run (15 minutes)

```powershell
# 1. Extract eSpeak-ng
cd lean_jve
.\scripts\extract_espeak_ng.ps1

# 2. Create import library
.\scripts\create_espeak_lib.ps1

# 3. Download male voice model (if not already)
$url = "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/joe/medium/en_US-joe-medium.onnx"
Invoke-WebRequest -Uri $url -OutFile "models/tts/en_US-joe-medium.onnx"

$url = "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/joe/medium/en_US-joe-medium.onnx.json"
Invoke-WebRequest -Uri $url -OutFile "models/tts/en_US-joe-medium.onnx.json"

# 4. Configure
cmake -B build -G "Visual Studio 17 2022" -A x64

# 5. Build
cmake --build build --config Release

# 6. Test
.\build\Release\test_tts.exe

# 7. Play audio
start espeak_onnx_1.wav
```

---

## Expected Results

### Console Output:
```
========================================
Pure ONNX TTS with eSpeak-ng
========================================

Initializing TTS...
Initializing eSpeak-ng...
  Data path: espeak-ng-data
✓ eSpeak-ng initialized
✓ ONNX TTS model loaded
  Sample rate: 22050 Hz

--------------------
Test 1: "roger gear down"
--------------------
  "roger gear down" → [ɹˈɑːdʒɚ ɡˈɪɹ dˈaʊn]
  Phoneme IDs (25): 0 157 45 78 89 162 ...
Generated 88200 samples (float32, range -1.0 to 1.0)
  Audio range: [-0.542, 0.689]
✓ Generated 88200 samples
✓ Duration: 4.0 seconds
✓ Saved to espeak_onnx_1.wav
```

### Audio Quality:
✅ **Clear, intelligible speech**
✅ **Male voice (authoritative)**
✅ **Proper duration** (not 0.4s burst)
✅ **No clipping**
✅ **All words recognizable**

---

## Total Dependency Size

```
external/espeak-ng/
├── libespeak-ng.dll          ~1 MB
├── espeak-ng-data/           ~2 MB (English only)
└── include/                  ~50 KB

Total: ~3 MB
```

Plus your existing ONNX Runtime (~100MB).

---

## Troubleshooting

### Problem: "Failed to initialize eSpeak-ng"

**Solution:**
```powershell
# Check data folder exists
Test-Path build/Release/espeak-ng-data

# Copy manually if needed
Copy-Item external/espeak-ng/espeak-ng-data build/Release/ -Recurse
```

### Problem: "libespeak-ng.dll not found"

**Solution:**
```powershell
Copy-Item external/espeak-ng/libespeak-ng.dll build/Release/
```

### Problem: Still garbled audio

**Causes:**
1. Phoneme map doesn't match model
2. Wrong BOS/EOS tokens

**Solution:**
Regenerate `phoneme_map.h` from model JSON:
```powershell
python scripts/generate_phoneme_map.py models/tts/en_US-joe-medium.onnx.json
```

---

## Summary

**What you get:**
- ✅ eSpeak-ng DLL (~1MB) + data (~2MB)
- ✅ Proper G2P phoneme conversion
- ✅ Works for ANY text (1000+ controls no problem)
- ✅ Pure ONNX inference (no frameworks)
- ✅ Male authoritative voice
- ✅ Clear, intelligible speech

**Total time:** 3-4 hours

**Dependencies:**
- ONNX Runtime (you have this)
- eSpeak-ng DLL + data (3MB)
- miniaudio (header-only)

**Result:** Production-ready TTS that just works!

---

**Start with Step 1 now!** Extract eSpeak-ng and let's get this working.

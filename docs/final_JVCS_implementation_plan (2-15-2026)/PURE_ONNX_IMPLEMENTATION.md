# Pure ONNX Inference Engine - Implementation Plan
## Zero Dependencies, Maximum Control

**Philosophy:** Bypass all frameworks. Use ONNX Runtime directly for both TTS and ASR.

---

## Architecture Overview

```
┌─────────────────────────────────────────────────────┐
│              Jester Voice Core                       │
│  ┌──────────────┐         ┌──────────────┐         │
│  │  TTS Session │         │  ASR Session │         │
│  │  (Piper.onnx)│         │(Whisper.onnx)│         │
│  └──────┬───────┘         └──────┬───────┘         │
│         │                        │                   │
│         └────────┬───────────────┘                   │
│                  │                                   │
│         ┌────────▼─────────┐                        │
│         │  ONNX Runtime    │                        │
│         │  (Single DLL)    │                        │
│         └──────────────────┘                        │
│                  │                                   │
│         ┌────────▼─────────┐                        │
│         │   miniaudio      │                        │
│         │  (Duplex I/O)    │                        │
│         └──────────────────┘                        │
└─────────────────────────────────────────────────────┘
```

**Key Principle:** 
- One dependency: ONNX Runtime (prebuilt binary)
- Two ONNX models: Piper (TTS), Whisper (ASR)
- One audio library: miniaudio (header-only)
- Total control over tensors and processing

---

## What Went Wrong Before (Analysis)

### Piper Attempt #1 & #2
**Problem:** Garbled audio from tensor scaling issues

**Root causes:**
1. Audio amplification (10x) → signal clipping → distortion
2. Missing/incorrect BOS/EOS tokens
3. Wrong phoneme ID mapping
4. Attempting complex phonemizer

**Solution:** 
- Use raw float32 output (no amplification)
- Proper token handling from model config
- Simple phoneme lookup from JSON

### Sherpa-ONNX Attempt
**Problem:** Dependency hell (Kaldi, OpenFST incompatible with modern toolchain)

**Solution:**
- Don't build Sherpa from source
- Use raw ONNX models directly with ORT

---

## Updated Document 02 - Pure ONNX TTS

Replace Hours 2-8 in original Document 02.

---

## Hour 1-2: Setup ONNX Runtime (30 minutes)

### Step 1: Download ONNX Runtime (15 minutes)

**File: `lean_jve/scripts/download_onnx_runtime.ps1`**

```powershell
Write-Host "Downloading ONNX Runtime..." -ForegroundColor Cyan

$OrtVersion = "1.17.1"
$OrtUrl = "https://github.com/microsoft/onnxruntime/releases/download/v$OrtVersion/onnxruntime-win-x64-$OrtVersion.zip"
$OrtZip = "external/onnxruntime.zip"
$OrtDir = "external/onnxruntime"

New-Item -ItemType Directory -Force -Path $OrtDir | Out-Null

if (Test-Path "$OrtDir/lib/onnxruntime.dll") {
    Write-Host "  Already exists" -ForegroundColor Gray
    exit 0
}

Write-Host "  Downloading..." -ForegroundColor Yellow
Invoke-WebRequest -Uri $OrtUrl -OutFile $OrtZip -UseBasicParsing

Write-Host "  Extracting..." -ForegroundColor Yellow
Expand-Archive -Path $OrtZip -DestinationPath $OrtDir -Force

# Flatten structure
Move-Item "$OrtDir/onnxruntime-win-x64-$OrtVersion/*" $OrtDir -Force
Remove-Item "$OrtDir/onnxruntime-win-x64-$OrtVersion" -Recurse
Remove-Item $OrtZip

Write-Host "  ✓ ONNX Runtime installed" -ForegroundColor Green

# Verify
if (Test-Path "$OrtDir/lib/onnxruntime.dll") {
    Write-Host "✓ Verification passed" -ForegroundColor Green
} else {
    Write-Host "✗ Verification failed" -ForegroundColor Red
    exit 1
}
```

### Step 2: Download Piper Model (15 minutes)

**File: `lean_jve/scripts/download_piper_model.ps1`**

```powershell
Write-Host "Downloading Piper TTS Model..." -ForegroundColor Cyan

$ModelDir = "models/tts"
New-Item -ItemType Directory -Force -Path $ModelDir | Out-Null

$BaseUrl = "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/medium"
$ModelFile = "$ModelDir/en_US-lessac-medium.onnx"
$ConfigFile = "$ModelDir/en_US-lessac-medium.onnx.json"

if ((Test-Path $ModelFile) -and (Test-Path $ConfigFile)) {
    Write-Host "  Already exists" -ForegroundColor Gray
    exit 0
}

Write-Host "  Downloading model (~63MB)..." -ForegroundColor Yellow
Invoke-WebRequest -Uri "$BaseUrl/en_US-lessac-medium.onnx" -OutFile $ModelFile -UseBasicParsing

Write-Host "  Downloading config..." -ForegroundColor Yellow
Invoke-WebRequest -Uri "$BaseUrl/en_US-lessac-medium.onnx.json" -OutFile $ConfigFile -UseBasicParsing

Write-Host "  ✓ Piper model downloaded" -ForegroundColor Green

# Parse config to extract phoneme map
Write-Host "  Extracting phoneme map..." -ForegroundColor Yellow

$config = Get-Content $ConfigFile | ConvertFrom-Json
$phonemeMap = $config.phoneme_id_map

# Create C++ header
$headerContent = @"
#pragma once
#include <unordered_map>
#include <string>

namespace LeanJVE {

// Auto-generated from model config
const std::unordered_map<std::string, int64_t> PHONEME_TO_ID = {
"@

foreach ($entry in $phonemeMap.PSObject.Properties) {
    $phoneme = $entry.Name.Replace('\', '\\').Replace('"', '\"')
    $id = $entry.Value
    $headerContent += "`n    {`"$phoneme`", $id},"
}

$headerContent += @"

};

// Special tokens
const int64_t BOS_ID = $($phonemeMap.'^');
const int64_t EOS_ID = $($phonemeMap.'$');
const int64_t PAD_ID = $($phonemeMap.'_');

} // namespace LeanJVE
"@

$headerContent | Out-File -FilePath "include/lean_jve/phoneme_map.h" -Encoding UTF8
Write-Host "  ✓ Phoneme map generated" -ForegroundColor Green
```

---

## Hour 2-4: Pure ONNX TTS Implementation

### Step 3: TTS Engine Header (20 minutes)

**File: `include/lean_jve/pure_onnx_tts.h`**

```cpp
#pragma once

#include <string>
#include <vector>
#include <memory>
#include <onnxruntime_cxx_api.h>

namespace LeanJVE {

/**
 * @brief Pure ONNX TTS Engine
 * 
 * Direct ONNX Runtime inference with Piper VITS model.
 * No framework overhead, maximum control.
 */
class PureOnnxTTS {
public:
    PureOnnxTTS();
    ~PureOnnxTTS();

    /**
     * @brief Initialize TTS with model
     * @param modelPath Path to .onnx model
     * @param configPath Path to .onnx.json config
     */
    bool Initialize(const std::string& modelPath, const std::string& configPath);

    /**
     * @brief Synthesize text to audio
     * @param text Input text
     * @param outAudio Output audio (float32, range -1.0 to 1.0)
     * @param sampleRate Output sample rate
     * @return true if successful
     */
    bool Synthesize(const std::string& text,
                   std::vector<float>& outAudio,
                   int& sampleRate);

    bool IsInitialized() const { return initialized_; }

private:
    // ONNX Runtime components
    std::unique_ptr<Ort::Env> env_;
    std::unique_ptr<Ort::Session> session_;
    Ort::SessionOptions sessionOptions_;
    Ort::AllocatorWithDefaultOptions allocator_;
    
    // Model configuration
    int sampleRate_;
    float noiseScale_;
    float lengthScale_;
    float noiseW_;
    
    bool initialized_;
    
    // Text processing
    std::vector<int64_t> TextToPhonemeIds(const std::string& text);
    
    // ONNX inference
    bool RunInference(const std::vector<int64_t>& phonemeIds,
                     std::vector<float>& audio);
    
    // Config loading
    bool LoadConfig(const std::string& configPath);
};

} // namespace LeanJVE
```

### Step 4: TTS Engine Implementation (90 minutes)

**File: `src/pure_onnx_tts.cpp`**

```cpp
#include "lean_jve/pure_onnx_tts.h"
#include "lean_jve/phoneme_map.h"
#include <iostream>
#include <fstream>
#include <algorithm>
#include <cctype>

// For JSON parsing (simple)
#include <sstream>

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
    // RAII cleanup
}

bool PureOnnxTTS::LoadConfig(const std::string& configPath) {
    std::ifstream file(configPath);
    if (!file.is_open()) {
        std::cerr << "Failed to open config: " << configPath << std::endl;
        return false;
    }
    
    // Read entire file
    std::string content((std::istreambuf_iterator<char>(file)),
                        std::istreambuf_iterator<char>());
    
    // Simple JSON parsing for sample_rate
    size_t pos = content.find("\"sample_rate\"");
    if (pos != std::string::npos) {
        size_t colon = content.find(":", pos);
        size_t comma = content.find_first_of(",}", colon);
        std::string value = content.substr(colon + 1, comma - colon - 1);
        
        // Trim whitespace
        value.erase(0, value.find_first_not_of(" \t\n\r"));
        value.erase(value.find_last_not_of(" \t\n\r") + 1);
        
        sampleRate_ = std::stoi(value);
    }
    
    std::cout << "Loaded config: sample_rate = " << sampleRate_ << std::endl;
    
    return true;
}

bool PureOnnxTTS::Initialize(const std::string& modelPath, 
                             const std::string& configPath) {
    try {
        // Load config
        if (!LoadConfig(configPath)) {
            return false;
        }
        
        // Initialize ONNX Runtime environment
        env_ = std::make_unique<Ort::Env>(
            ORT_LOGGING_LEVEL_WARNING,
            "PureOnnxTTS"
        );
        
        // Configure session options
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

std::vector<int64_t> PureOnnxTTS::TextToPhonemeIds(const std::string& text) {
    std::vector<int64_t> ids;
    
    // Add BOS token
    ids.push_back(BOS_ID);
    
    // Convert to lowercase
    std::string lower = text;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    
    // Very simple phoneme conversion
    // In production, use espeak-ng or a proper G2P model
    for (char c : lower) {
        if (c == ' ') {
            // Space → pause
            ids.push_back(PAD_ID);
        } else if (std::isalpha(c)) {
            // Letter → phoneme (simplified)
            std::string phoneme(1, c);
            
            // Look up in map
            if (PHONEME_TO_ID.count(phoneme)) {
                ids.push_back(PHONEME_TO_ID.at(phoneme));
            }
        }
    }
    
    // Add EOS token
    ids.push_back(EOS_ID);
    
    return ids;
}

bool PureOnnxTTS::RunInference(const std::vector<int64_t>& phonemeIds,
                               std::vector<float>& audio) {
    try {
        auto memoryInfo = Ort::MemoryInfo::CreateCpu(
            OrtArenaAllocator,
            OrtMemTypeDefault
        );
        
        // Input tensor: phoneme IDs [1, sequence_length]
        std::vector<int64_t> inputShape = {1, static_cast<int64_t>(phonemeIds.size())};
        
        // Must copy because ONNX needs non-const
        std::vector<int64_t> phonemeIdsCopy = phonemeIds;
        
        Ort::Value inputTensor = Ort::Value::CreateTensor<int64_t>(
            memoryInfo,
            phonemeIdsCopy.data(),
            phonemeIdsCopy.size(),
            inputShape.data(),
            inputShape.size()
        );
        
        // Scales tensor: [noise_scale, length_scale, noise_w]
        std::vector<float> scales = {noiseScale_, lengthScale_, noiseW_};
        std::vector<int64_t> scalesShape = {3};
        
        Ort::Value scalesTensor = Ort::Value::CreateTensor<float>(
            memoryInfo,
            scales.data(),
            scales.size(),
            scalesShape.data(),
            scalesShape.size()
        );
        
        // Input names (check with Netron if needed)
        const char* inputNames[] = {"input", "scales"};
        const char* outputNames[] = {"output"};
        
        std::vector<Ort::Value> inputTensors;
        inputTensors.push_back(std::move(inputTensor));
        inputTensors.push_back(std::move(scalesTensor));
        
        // Run inference
        auto outputTensors = session_->Run(
            Ort::RunOptions{nullptr},
            inputNames,
            inputTensors.data(),
            2,
            outputNames,
            1
        );
        
        // Get output audio
        float* audioData = outputTensors[0].GetTensorMutableData<float>();
        auto shape = outputTensors[0].GetTensorTypeAndShapeInfo().GetShape();
        
        size_t audioSize = 1;
        for (auto dim : shape) {
            audioSize *= dim;
        }
        
        // CRITICAL: Copy raw float32 output (NO AMPLIFICATION!)
        audio.assign(audioData, audioData + audioSize);
        
        std::cout << "Generated " << audioSize << " samples (float32, range -1.0 to 1.0)" << std::endl;
        
        // Debug: Check audio range
        float minVal = *std::min_element(audio.begin(), audio.end());
        float maxVal = *std::max_element(audio.begin(), audio.end());
        std::cout << "  Audio range: [" << minVal << ", " << maxVal << "]" << std::endl;
        
        // Verify audio is in valid range
        if (minVal < -2.0f || maxVal > 2.0f) {
            std::cerr << "WARNING: Audio out of expected range!" << std::endl;
        }
        
        return true;
        
    } catch (const Ort::Exception& e) {
        std::cerr << "ONNX inference error: " << e.what() << std::endl;
        return false;
    }
}

bool PureOnnxTTS::Synthesize(const std::string& text,
                             std::vector<float>& outAudio,
                             int& sampleRate) {
    if (!initialized_) {
        std::cerr << "TTS not initialized" << std::endl;
        return false;
    }
    
    if (text.empty()) {
        std::cerr << "Empty text" << std::endl;
        return false;
    }
    
    std::cout << "Synthesizing: \"" << text << "\"" << std::endl;
    
    // Convert text to phoneme IDs
    auto phonemeIds = TextToPhonemeIds(text);
    
    std::cout << "Phoneme IDs (" << phonemeIds.size() << "): ";
    for (size_t i = 0; i < std::min(phonemeIds.size(), size_t(20)); ++i) {
        std::cout << phonemeIds[i] << " ";
    }
    if (phonemeIds.size() > 20) std::cout << "...";
    std::cout << std::endl;
    
    // Run inference
    if (!RunInference(phonemeIds, outAudio)) {
        return false;
    }
    
    sampleRate = sampleRate_;
    
    return true;
}

} // namespace LeanJVE
```

**Key differences from previous attempts:**

1. ✅ **NO AMPLIFICATION** - Uses raw float32 output
2. ✅ **Proper token handling** - BOS/EOS from generated header
3. ✅ **Range checking** - Verifies output is valid
4. ✅ **Direct ONNX** - No framework overhead

---

## Hour 4-5: Testing Pure ONNX TTS

### Step 5: Create Test (30 minutes)

**File: `tests/test_pure_onnx_tts.cpp`**

```cpp
#include "lean_jve/pure_onnx_tts.h"
#include <iostream>
#include <fstream>
#include <algorithm>

bool WriteWAV(const std::string& filename,
              const std::vector<float>& audio,
              int sampleRate) {
    std::ofstream file(filename, std::ios::binary);
    if (!file) return false;
    
    // Convert float32 to int16
    std::vector<int16_t> pcm(audio.size());
    for (size_t i = 0; i < audio.size(); ++i) {
        // Clamp to [-1.0, 1.0] then scale to int16
        float sample = std::max(-1.0f, std::min(1.0f, audio[i]));
        pcm[i] = static_cast<int16_t>(sample * 32767.0f);
    }
    
    // WAV header
    int32_t dataSize = pcm.size() * sizeof(int16_t);
    int32_t fileSize = 36 + dataSize;
    
    file.write("RIFF", 4);
    file.write(reinterpret_cast<char*>(&fileSize), 4);
    file.write("WAVE", 4);
    
    file.write("fmt ", 4);
    int32_t fmtSize = 16;
    int16_t audioFormat = 1;
    int16_t numChannels = 1;
    int16_t bitsPerSample = 16;
    int32_t byteRate = sampleRate * numChannels * (bitsPerSample / 8);
    int16_t blockAlign = numChannels * (bitsPerSample / 8);
    
    file.write(reinterpret_cast<char*>(&fmtSize), 4);
    file.write(reinterpret_cast<char*>(&audioFormat), 2);
    file.write(reinterpret_cast<char*>(&numChannels), 2);
    file.write(reinterpret_cast<char*>(&sampleRate), 4);
    file.write(reinterpret_cast<char*>(&byteRate), 4);
    file.write(reinterpret_cast<char*>(&blockAlign), 2);
    file.write(reinterpret_cast<char*>(&bitsPerSample), 2);
    
    file.write("data", 4);
    file.write(reinterpret_cast<char*>(&dataSize), 4);
    file.write(reinterpret_cast<char*>(pcm.data()), dataSize);
    
    return true;
}

int main() {
    std::cout << "========================================\n";
    std::cout << "Pure ONNX TTS Test\n";
    std::cout << "========================================\n\n";
    
    LeanJVE::PureOnnxTTS tts;
    
    std::string modelPath = "models/tts/en_US-lessac-medium.onnx";
    std::string configPath = "models/tts/en_US-lessac-medium.onnx.json";
    
    std::cout << "Initializing TTS...\n";
    if (!tts.Initialize(modelPath, configPath)) {
        std::cerr << "Failed to initialize\n";
        return 1;
    }
    
    std::cout << "\n";
    
    // Test phrases
    std::vector<std::string> phrases = {
        "roger gear down",
        "master arm on",
        "flaps full"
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
        
        std::cout << "✓ Generated " << audio.size() << " samples\n";
        
        std::string filename = "pure_onnx_" + std::to_string(i+1) + ".wav";
        if (WriteWAV(filename, audio, sampleRate)) {
            std::cout << "✓ Saved to " << filename << "\n";
        }
        
        std::cout << "\n";
    }
    
    std::cout << "========================================\n";
    std::cout << "Test complete!\n";
    std::cout << "========================================\n\n";
    std::cout << "CRITICAL: Play WAV files and verify:\n";
    std::cout << "  - Audio is clear (not garbled)\n";
    std::cout << "  - No clipping/distortion\n";
    std::cout << "  - Words are intelligible\n\n";
    std::cout << "If still garbled, the problem is phoneme mapping,\n";
    std::cout << "NOT tensor scaling (we're using raw float32).\n";
    
    return 0;
}
```

---

## CMakeLists.txt

**File: `lean_jve/CMakeLists.txt`**

```cmake
cmake_minimum_required(VERSION 3.20)
project(LeanJVE VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ONNX Runtime (prebuilt)
set(ORT_ROOT "${CMAKE_SOURCE_DIR}/external/onnxruntime")
set(ORT_INCLUDE "${ORT_ROOT}/include")
set(ORT_LIB "${ORT_ROOT}/lib/onnxruntime.lib")
set(ORT_DLL "${ORT_ROOT}/lib/onnxruntime.dll")

if(NOT EXISTS "${ORT_DLL}")
    message(FATAL_ERROR "ONNX Runtime not found. Run scripts/download_onnx_runtime.ps1")
endif()

# miniaudio
set(MINIAUDIO_INCLUDE "${CMAKE_SOURCE_DIR}/external/miniaudio")

# Lean JVE Library
add_library(lean_jve STATIC
    src/pure_onnx_tts.cpp
)

target_include_directories(lean_jve PUBLIC
    ${CMAKE_SOURCE_DIR}/include
    ${ORT_INCLUDE}
    ${MINIAUDIO_INCLUDE}
)

target_link_libraries(lean_jve PUBLIC
    ${ORT_LIB}
)

# Copy DLL
add_custom_command(TARGET lean_jve POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ORT_DLL}"
        "$<TARGET_FILE_DIR:lean_jve>"
)

# Test
add_executable(test_pure_onnx_tts tests/test_pure_onnx_tts.cpp)
target_link_libraries(test_pure_onnx_tts lean_jve)

add_custom_command(TARGET test_pure_onnx_tts POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ORT_DLL}"
        "$<TARGET_FILE_DIR:test_pure_onnx_tts>"
)
```

---

## Build and Test Procedure

```powershell
# 1. Download dependencies
cd lean_jve
.\scripts\download_onnx_runtime.ps1
.\scripts\download_piper_model.ps1

# 2. Configure
cmake -B build -G "Visual Studio 17 2022" -A x64

# 3. Build
cmake --build build --config Release

# 4. Test
.\build\Release\test_pure_onnx_tts.exe

# 5. Play audio
start pure_onnx_1.wav
```

---

## Expected Results

### If It Works
```
Generated 44100 samples (float32, range -1.0 to 1.0)
  Audio range: [-0.82, 0.79]
✓ Generated 44100 samples
✓ Saved to pure_onnx_1.wav
```

**Play the WAV:** Should hear clear speech!

### If Still Garbled

**The problem is phoneme mapping**, not tensor scaling.

**Solution:** Use eSpeak-ng for phoneme generation:

```cpp
// Instead of TextToPhonemeIds():
std::vector<int64_t> PureOnnxTTS::TextToPhonemeIds(const std::string& text) {
    // Call eSpeak-ng to get IPA phonemes
    const char* phonemes = espeak_TextToPhonemes(
        (const void*)text.c_str(),
        espeakCHARS_AUTO,
        espeakPHONEMES_IPA
    );
    
    // Convert IPA phonemes to IDs using PHONEME_TO_ID map
    // ...
}
```

This requires eSpeak-ng DLL but gives correct phonemes.

---

## Decision Point

After running this test:

### If Audio is Clear ✅
- Continue with pure ONNX approach
- Add Whisper ASR (same pattern)
- You've succeeded!

### If Audio is Still Garbled ❌
- The simple phoneme mapping isn't enough
- **FALLBACK TO SAPI** (your stated fallback)
- eSpeak-ng phonemes + Piper is possible but complex

---

## Why This Might Work When Previous Attempts Failed

1. **NO AMPLIFICATION** - Raw float32 output
2. **Direct ONNX** - No framework corruption
3. **Proper tokens** - BOS/EOS from config
4. **Range checking** - Validates output
5. **Zero dependencies** - Just ORT + miniaudio

---

## Estimated Time

- Setup: 30 min
- Implementation: 2 hours
- Testing: 30 min
- **Total: 3 hours**

**If successful:** Continue to ASR
**If failed:** Fall back to SAPI (as planned)

---

**Ready to implement?** This is your "one more try" with maximum control.

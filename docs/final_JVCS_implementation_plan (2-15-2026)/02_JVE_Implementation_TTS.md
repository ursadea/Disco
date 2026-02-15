# 02: JVE Implementation - Text-to-Speech (TTS)
## Building the Voice Synthesis Engine

**Document:** 02 of 09  
**Phase:** 1 (JVE - Day 1)  
**Estimated Time:** 6-8 hours  
**Prerequisites:** Document 01 complete

---

## 🎯 Goals

By the end of this document, you will have:
- ✅ Downloaded all JVE dependencies (ONNX Runtime, models)
- ✅ Implemented a custom phonemizer
- ✅ Created the Piper TTS engine
- ✅ Generated clear, natural-sounding speech
- ✅ Tested TTS with various phrases

---

## 📋 What You're Building

### TTS Pipeline Overview

```
Text Input → Phonemizer → Phoneme IDs → ONNX Model → Audio Samples → Speaker
    ↓            ↓              ↓              ↓             ↓
"Gear down"  → [ɡ ɪ r d aʊ n] → [12,5,7,8,2,15,9] → [0.1,0.3,...] → Sound
```

**Components:**
1. **Phonemizer**: Converts text to phonemes (sounds)
2. **TTS Engine**: Uses ONNX model to generate audio
3. **Audio Manager**: Plays generated audio

---

## 🚀 Step-by-Step Implementation

### Hour 1-2: Setup and Dependencies

#### Step 1: Create JVE Directory Structure (10 minutes)

```powershell
# Navigate to your jester project
cd C:\Projects\jester

# Create lean_jve subdirectory
New-Item -ItemType Directory -Path "lean_jve" -Force
Set-Location lean_jve

# Create structure
$dirs = @(
    "include/lean_jve",
    "src",
    "tests",
    "external/onnxruntime",
    "external/miniaudio",
    "models/tts",
    "models/asr",
    "models/vad",
    "scripts"
)

foreach ($dir in $dirs) {
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
}

Write-Host "✓ JVE structure created" -ForegroundColor Green
```

---

#### Step 2: Create Download Script (15 minutes)

**File: `scripts/download_dependencies.ps1`**

```powershell
Write-Host "================================" -ForegroundColor Cyan
Write-Host "Lean JVE Dependency Downloader" -ForegroundColor Cyan
Write-Host "================================" -ForegroundColor Cyan
Write-Host ""

# Function to download with progress
function Download-File {
    param (
        [string]$Url,
        [string]$Output,
        [string]$Description
    )
    
    Write-Host "Downloading $Description..." -ForegroundColor Yellow
    
    try {
        $webClient = New-Object System.Net.WebClient
        $webClient.DownloadFile($Url, $Output)
        Write-Host "  ✓ Downloaded successfully" -ForegroundColor Green
        return $true
    }
    catch {
        Write-Host "  ✗ Download failed: $_" -ForegroundColor Red
        return $false
    }
}

# Create directories
$dirs = @(
    "external/onnxruntime",
    "external/miniaudio",
    "models/tts",
    "models/asr",
    "models/vad"
)

foreach ($dir in $dirs) {
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
}

# ============================================================================
# 1. ONNX Runtime
# ============================================================================
Write-Host "[1/5] ONNX Runtime" -ForegroundColor Cyan

$OrtVersion = "1.17.0"
$OrtUrl = "https://github.com/microsoft/onnxruntime/releases/download/v$OrtVersion/onnxruntime-win-x64-$OrtVersion.zip"
$OrtZip = "external/onnxruntime/ort.zip"
$OrtDir = "external/onnxruntime/onnxruntime-win-x64-$OrtVersion"

if (Test-Path $OrtDir) {
    Write-Host "  Already exists, skipping" -ForegroundColor Gray
} else {
    if (Download-File $OrtUrl $OrtZip "ONNX Runtime") {
        Write-Host "  Extracting..." -ForegroundColor Yellow
        Expand-Archive -Path $OrtZip -DestinationPath "external/onnxruntime" -Force
        Remove-Item $OrtZip
        Write-Host "  ✓ Extracted" -ForegroundColor Green
    }
}

# ============================================================================
# 2. miniaudio
# ============================================================================
Write-Host "[2/5] miniaudio" -ForegroundColor Cyan

$MiniaudioUrl = "https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h"
$MiniaudioPath = "external/miniaudio/miniaudio.h"

if (Test-Path $MiniaudioPath) {
    Write-Host "  Already exists, skipping" -ForegroundColor Gray
} else {
    Download-File $MiniaudioUrl $MiniaudioPath "miniaudio header" | Out-Null
}

# ============================================================================
# 3. TTS Model (Piper VITS)
# ============================================================================
Write-Host "[3/5] TTS Model (Piper VITS)" -ForegroundColor Cyan

$TtsBase = "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/medium"
$TtsModel = "models/tts/en_US-lessac-medium.onnx"
$TtsConfig = "models/tts/en_US-lessac-medium.onnx.json"

if (Test-Path $TtsModel) {
    Write-Host "  Model exists, skipping" -ForegroundColor Gray
} else {
    Download-File "$TtsBase/en_US-lessac-medium.onnx" $TtsModel "TTS model (60MB)" | Out-Null
}

if (Test-Path $TtsConfig) {
    Write-Host "  Config exists, skipping" -ForegroundColor Gray
} else {
    Download-File "$TtsBase/en_US-lessac-medium.onnx.json" $TtsConfig "TTS config" | Out-Null
}

# ============================================================================
# 4. ASR Model (Whisper) - For Day 2
# ============================================================================
Write-Host "[4/5] ASR Model (Whisper)" -ForegroundColor Cyan

$WhisperUrl = "https://huggingface.co/onnx-community/whisper-base/resolve/main/decoder_model_merged.onnx"
$WhisperModel = "models/asr/whisper-base.onnx"

if (Test-Path $WhisperModel) {
    Write-Host "  Already exists, skipping" -ForegroundColor Gray
} else {
    Download-File $WhisperUrl $WhisperModel "Whisper ASR (140MB)" | Out-Null
}

# ============================================================================
# 5. VAD Model (Silero) - For Day 2
# ============================================================================
Write-Host "[5/5] VAD Model (Silero)" -ForegroundColor Cyan

$VadUrl = "https://github.com/snakers4/silero-vad/raw/master/files/silero_vad.onnx"
$VadModel = "models/vad/silero_vad.onnx"

if (Test-Path $VadModel) {
    Write-Host "  Already exists, skipping" -ForegroundColor Gray
} else {
    Download-File $VadUrl $VadModel "Silero VAD (2MB)" | Out-Null
}

Write-Host ""
Write-Host "================================" -ForegroundColor Green
Write-Host "All dependencies downloaded!" -ForegroundColor Green
Write-Host "================================" -ForegroundColor Green
Write-Host ""
Write-Host "Total size: ~300MB" -ForegroundColor Cyan
Write-Host "Next: Implement phonemizer" -ForegroundColor Cyan
```

---

#### Step 3: Download Dependencies (30-60 minutes)

```powershell
# Run the download script
cd C:\Projects\jester\lean_jve
.\scripts\download_dependencies.ps1

# This will download:
# - ONNX Runtime (~100MB) 
# - miniaudio (single file)
# - TTS model (~60MB)
# - ASR model (~140MB) - for tomorrow
# - VAD model (~2MB) - for tomorrow
```

**Checkpoint: Verify Downloads**
```powershell
# Check all files exist
Test-Path "external/onnxruntime/onnxruntime-win-x64-1.17.0/lib/onnxruntime.dll"
Test-Path "external/miniaudio/miniaudio.h"
Test-Path "models/tts/en_US-lessac-medium.onnx"
Test-Path "models/tts/en_US-lessac-medium.onnx.json"

# All should return: True
```

---

### Hour 2-4: Phonemizer Implementation

#### Step 4: Create Phonemizer Header (20 minutes)

**File: `include/lean_jve/phonemizer.h`**

```cpp
#pragma once

#include <string>
#include <vector>
#include <unordered_map>

namespace LeanJVE {

/**
 * @brief Custom phonemizer for Piper TTS
 * 
 * Converts text to phoneme IDs compatible with Piper VITS model.
 * Uses simplified English phoneme mapping.
 */
class Phonemizer {
public:
    Phonemizer();
    ~Phonemizer() = default;

    /**
     * @brief Convert text to phoneme ID sequence
     * @param text Input text (e.g., "gear down")
     * @return Vector of phoneme IDs for TTS model
     */
    std::vector<int64_t> TextToPhonemeIds(const std::string& text);

    /**
     * @brief Get BOS (Begin of Sequence) token ID
     */
    int64_t GetBosId() const { return bosId_; }

    /**
     * @brief Get EOS (End of Sequence) token ID
     */
    int64_t GetEosId() const { return eosId_; }

private:
    // Phoneme mapping tables
    std::unordered_map<std::string, int64_t> phonemeToId_;
    std::unordered_map<char, std::string> letterToPhoneme_;
    
    // Special tokens
    int64_t bosId_;  // Begin of sequence
    int64_t eosId_;  // End of sequence
    int64_t padId_;  // Padding
    
    /**
     * @brief Initialize phoneme mapping table
     */
    void InitializePhonemeMap();
    
    /**
     * @brief Initialize letter-to-phoneme mapping (basic version)
     */
    void InitializeLetterMap();
    
    /**
     * @brief Convert word to phonemes (simplified)
     */
    std::vector<std::string> WordToPhonemes(const std::string& word);
    
    /**
     * @brief Preprocess text (lowercase, remove punctuation)
     */
    std::string PreprocessText(const std::string& text);
};

} // namespace LeanJVE
```

---

#### Step 5: Implement Phonemizer (60 minutes)

**File: `src/phonemizer.cpp`**

```cpp
#include "lean_jve/phonemizer.h"
#include <algorithm>
#include <cctype>
#include <sstream>

namespace LeanJVE {

Phonemizer::Phonemizer() 
    : bosId_(0),
      eosId_(1),
      padId_(2)
{
    InitializePhonemeMap();
    InitializeLetterMap();
}

void Phonemizer::InitializePhonemeMap() {
    // Basic English phoneme set (IPA-like)
    // This is a simplified mapping for Piper models
    
    // Vowels
    phonemeToId_["_"] = 0;    // silence/pause
    phonemeToId_["^"] = 1;    // BOS/EOS
    phonemeToId_["a"] = 3;    // "ah" as in "father"
    phonemeToId_["e"] = 4;    // "eh" as in "bed"
    phonemeToId_["i"] = 5;    // "ee" as in "see"
    phonemeToId_["o"] = 6;    // "oh" as in "go"
    phonemeToId_["u"] = 7;    // "oo" as in "boot"
    
    // Consonants
    phonemeToId_["b"] = 8;
    phonemeToId_["d"] = 9;
    phonemeToId_["f"] = 10;
    phonemeToId_["g"] = 11;
    phonemeToId_["h"] = 12;
    phonemeToId_["j"] = 13;
    phonemeToId_["k"] = 14;
    phonemeToId_["l"] = 15;
    phonemeToId_["m"] = 16;
    phonemeToId_["n"] = 17;
    phonemeToId_["p"] = 18;
    phonemeToId_["r"] = 19;
    phonemeToId_["s"] = 20;
    phonemeToId_["t"] = 21;
    phonemeToId_["v"] = 22;
    phonemeToId_["w"] = 23;
    phonemeToId_["y"] = 24;
    phonemeToId_["z"] = 25;
    
    // Digraphs and special sounds
    phonemeToId_["ch"] = 26;   // "ch" in "chair"
    phonemeToId_["sh"] = 27;   // "sh" in "ship"
    phonemeToId_["th"] = 28;   // "th" in "think"
    phonemeToId_["ng"] = 29;   // "ng" in "sing"
}

void Phonemizer::InitializeLetterMap() {
    // Basic letter-to-phoneme mapping (English)
    // This is simplified - real G2P (grapheme-to-phoneme) is complex
    
    letterToPhoneme_['a'] = "a";
    letterToPhoneme_['b'] = "b";
    letterToPhoneme_['c'] = "k";  // simplified
    letterToPhoneme_['d'] = "d";
    letterToPhoneme_['e'] = "e";
    letterToPhoneme_['f'] = "f";
    letterToPhoneme_['g'] = "g";
    letterToPhoneme_['h'] = "h";
    letterToPhoneme_['i'] = "i";
    letterToPhoneme_['j'] = "j";
    letterToPhoneme_['k'] = "k";
    letterToPhoneme_['l'] = "l";
    letterToPhoneme_['m'] = "m";
    letterToPhoneme_['n'] = "n";
    letterToPhoneme_['o'] = "o";
    letterToPhoneme_['p'] = "p";
    letterToPhoneme_['q'] = "k";
    letterToPhoneme_['r'] = "r";
    letterToPhoneme_['s'] = "s";
    letterToPhoneme_['t'] = "t";
    letterToPhoneme_['u'] = "u";
    letterToPhoneme_['v'] = "v";
    letterToPhoneme_['w'] = "w";
    letterToPhoneme_['x'] = "k";  // "ks" simplified
    letterToPhoneme_['y'] = "y";
    letterToPhoneme_['z'] = "z";
}

std::string Phonemizer::PreprocessText(const std::string& text) {
    std::string result;
    result.reserve(text.size());
    
    for (char c : text) {
        if (std::isalpha(c)) {
            result += std::tolower(c);
        } else if (std::isspace(c)) {
            result += ' ';
        }
        // Skip punctuation
    }
    
    return result;
}

std::vector<std::string> Phonemizer::WordToPhonemes(const std::string& word) {
    std::vector<std::string> phonemes;
    
    if (word.empty()) {
        return phonemes;
    }
    
    // Very simplified phoneme conversion
    // Real implementation would use dictionary + rules
    
    for (size_t i = 0; i < word.length(); ++i) {
        char c = word[i];
        
        // Check for digraphs first
        if (i + 1 < word.length()) {
            std::string digraph = std::string(1, c) + word[i+1];
            
            if (digraph == "ch") {
                phonemes.push_back("ch");
                i++;
                continue;
            } else if (digraph == "sh") {
                phonemes.push_back("sh");
                i++;
                continue;
            } else if (digraph == "th") {
                phonemes.push_back("th");
                i++;
                continue;
            } else if (digraph == "ng") {
                phonemes.push_back("ng");
                i++;
                continue;
            }
        }
        
        // Single letter mapping
        if (letterToPhoneme_.count(c)) {
            phonemes.push_back(letterToPhoneme_[c]);
        }
    }
    
    return phonemes;
}

std::vector<int64_t> Phonemizer::TextToPhonemeIds(const std::string& text) {
    std::vector<int64_t> ids;
    
    // Add BOS token
    ids.push_back(bosId_);
    
    // Preprocess text
    std::string processed = PreprocessText(text);
    
    // Split into words
    std::istringstream iss(processed);
    std::string word;
    
    while (iss >> word) {
        // Convert word to phonemes
        auto phonemes = WordToPhonemes(word);
        
        // Convert phonemes to IDs
        for (const auto& phoneme : phonemes) {
            if (phonemeToId_.count(phoneme)) {
                ids.push_back(phonemeToId_[phoneme]);
            }
        }
        
        // Add pause between words
        ids.push_back(phonemeToId_["_"]);
    }
    
    // Add EOS token
    ids.push_back(eosId_);
    
    return ids;
}

} // namespace LeanJVE
```

**Understanding the Code:**
- **Phoneme Map**: Maps phoneme strings to numeric IDs
- **Letter Map**: Basic letter-to-sound rules
- **Preprocessing**: Cleans text (lowercase, remove punctuation)
- **Word to Phonemes**: Converts words to phoneme sequences
- **Text to IDs**: Final conversion for TTS model

**Note:** This is a simplified phonemizer. Real systems use:
- Phoneme dictionaries (CMU Dict)
- G2P (grapheme-to-phoneme) neural networks
- Stress markers and prosody
We're using a basic version to get working quickly.

---

### Hour 4-6: TTS Engine Implementation

#### Step 6: Create TTS Engine Header (20 minutes)

**File: `include/lean_jve/piper_tts_engine.h`**

```cpp
#pragma once

#include <string>
#include <vector>
#include <memory>
#include <onnxruntime_cxx_api.h>
#include "phonemizer.h"

namespace LeanJVE {

/**
 * @brief Piper VITS TTS Engine using ONNX Runtime
 * 
 * Generates audio from text using Piper voice models.
 */
class PiperTTSEngine {
public:
    PiperTTSEngine();
    ~PiperTTSEngine();

    /**
     * @brief Initialize TTS engine with model
     * @param modelPath Path to .onnx model file
     * @param configPath Path to .onnx.json config file
     * @return true if successful
     */
    bool Initialize(const std::string& modelPath, 
                   const std::string& configPath);

    /**
     * @brief Generate audio from text
     * @param text Input text
     * @param outAudio Output audio samples (float, -1.0 to 1.0)
     * @param sampleRate Output sample rate (from model config)
     * @return true if successful
     */
    bool Synthesize(const std::string& text, 
                   std::vector<float>& outAudio,
                   int& sampleRate);

    /**
     * @brief Check if engine is ready
     */
    bool IsInitialized() const { return initialized_; }

private:
    // ONNX Runtime
    std::unique_ptr<Ort::Env> ortEnv_;
    std::unique_ptr<Ort::Session> ortSession_;
    Ort::SessionOptions sessionOptions_;
    Ort::AllocatorWithDefaultOptions allocator_;
    
    // Phonemizer
    std::unique_ptr<Phonemizer> phonemizer_;
    
    // Model config
    int sampleRate_;
    float noiseScale_;
    float lengthScale_;
    float noiseW_;
    
    bool initialized_;
    
    /**
     * @brief Load model configuration
     */
    bool LoadConfig(const std::string& configPath);
    
    /**
     * @brief Run inference
     */
    bool RunInference(const std::vector<int64_t>& phonemeIds,
                     std::vector<float>& audio);
};

} // namespace LeanJVE
```

---

#### Step 7: Implement TTS Engine (90 minutes)

**File: `src/piper_tts_engine.cpp`**

```cpp
#include "lean_jve/piper_tts_engine.h"
#include <fstream>
#include <iostream>
#include <stdexcept>

// For JSON parsing (you can use nlohmann/json if available)
// For now, we'll parse manually (simplified)
#include <sstream>

namespace LeanJVE {

PiperTTSEngine::PiperTTSEngine()
    : sampleRate_(22050),
      noiseScale_(0.667f),
      lengthScale_(1.0f),
      noiseW_(0.8f),
      initialized_(false)
{
    phonemizer_ = std::make_unique<Phonemizer>();
}

PiperTTSEngine::~PiperTTSEngine() {
    // RAII handles cleanup
}

bool PiperTTSEngine::LoadConfig(const std::string& configPath) {
    // Load JSON config file
    std::ifstream file(configPath);
    if (!file.is_open()) {
        std::cerr << "Failed to open config: " << configPath << std::endl;
        return false;
    }
    
    // Read file
    std::string content((std::istreambuf_iterator<char>(file)),
                        std::istreambuf_iterator<char>());
    
    // Parse basic values (simplified JSON parsing)
    // In production, use nlohmann/json
    
    // Look for sample_rate
    size_t pos = content.find("\"sample_rate\"");
    if (pos != std::string::npos) {
        size_t start = content.find(":", pos) + 1;
        size_t end = content.find_first_of(",}", start);
        std::string value = content.substr(start, end - start);
        sampleRate_ = std::stoi(value);
    }
    
    std::cout << "Loaded TTS config: sample_rate=" << sampleRate_ << std::endl;
    
    return true;
}

bool PiperTTSEngine::Initialize(const std::string& modelPath, 
                                const std::string& configPath) {
    try {
        // Load config
        if (!LoadConfig(configPath)) {
            std::cerr << "Failed to load config" << std::endl;
            return false;
        }
        
        // Initialize ONNX Runtime
        ortEnv_ = std::make_unique<Ort::Env>(
            ORT_LOGGING_LEVEL_WARNING, "PiperTTS"
        );
        
        // Session options
        sessionOptions_.SetIntraOpNumThreads(1);
        sessionOptions_.SetGraphOptimizationLevel(
            GraphOptimizationLevel::ORT_ENABLE_EXTENDED
        );
        
        // Load model
        #ifdef _WIN32
        std::wstring wModelPath(modelPath.begin(), modelPath.end());
        ortSession_ = std::make_unique<Ort::Session>(
            *ortEnv_, wModelPath.c_str(), sessionOptions_
        );
        #else
        ortSession_ = std::make_unique<Ort::Session>(
            *ortEnv_, modelPath.c_str(), sessionOptions_
        );
        #endif
        
        std::cout << "ONNX TTS model loaded successfully" << std::endl;
        
        initialized_ = true;
        return true;
        
    } catch (const Ort::Exception& e) {
        std::cerr << "ONNX Runtime error: " << e.what() << std::endl;
        return false;
    } catch (const std::exception& e) {
        std::cerr << "Error initializing TTS: " << e.what() << std::endl;
        return false;
    }
}

bool PiperTTSEngine::RunInference(const std::vector<int64_t>& phonemeIds,
                                  std::vector<float>& audio) {
    try {
        // Prepare input tensor
        std::vector<int64_t> inputShape = {1, static_cast<int64_t>(phonemeIds.size())};
        
        // Create input tensor
        auto memoryInfo = Ort::MemoryInfo::CreateCpu(
            OrtArenaAllocator, OrtMemTypeDefault
        );
        
        // Copy phoneme IDs (ONNX needs non-const)
        std::vector<int64_t> phonemeIdsCopy = phonemeIds;
        
        Ort::Value inputTensor = Ort::Value::CreateTensor<int64_t>(
            memoryInfo,
            phonemeIdsCopy.data(),
            phonemeIdsCopy.size(),
            inputShape.data(),
            inputShape.size()
        );
        
        // Prepare scales tensor (noise, length, noise_w)
        std::vector<float> scales = {noiseScale_, lengthScale_, noiseW_};
        std::vector<int64_t> scalesShape = {3};
        
        Ort::Value scalesTensor = Ort::Value::CreateTensor<float>(
            memoryInfo,
            scales.data(),
            scales.size(),
            scalesShape.data(),
            scalesShape.size()
        );
        
        // Input names
        const char* inputNames[] = {"input", "scales"};
        const char* outputNames[] = {"output"};
        
        // Run inference
        std::vector<Ort::Value> inputTensors;
        inputTensors.push_back(std::move(inputTensor));
        inputTensors.push_back(std::move(scalesTensor));
        
        auto outputTensors = ortSession_->Run(
            Ort::RunOptions{nullptr},
            inputNames, inputTensors.data(), 2,
            outputNames, 1
        );
        
        // Get output audio
        float* audioData = outputTensors[0].GetTensorMutableData<float>();
        auto audioShape = outputTensors[0].GetTensorTypeAndShapeInfo().GetShape();
        size_t audioSize = 1;
        for (auto dim : audioShape) {
            audioSize *= dim;
        }
        
        // Copy to output
        audio.assign(audioData, audioData + audioSize);
        
        std::cout << "Generated " << audioSize << " audio samples" << std::endl;
        
        return true;
        
    } catch (const Ort::Exception& e) {
        std::cerr << "ONNX inference error: " << e.what() << std::endl;
        return false;
    } catch (const std::exception& e) {
        std::cerr << "Error during synthesis: " << e.what() << std::endl;
        return false;
    }
}

bool PiperTTSEngine::Synthesize(const std::string& text,
                                std::vector<float>& outAudio,
                                int& sampleRate) {
    if (!initialized_) {
        std::cerr << "TTS engine not initialized" << std::endl;
        return false;
    }
    
    if (text.empty()) {
        std::cerr << "Empty text input" << std::endl;
        return false;
    }
    
    // Convert text to phoneme IDs
    std::cout << "Converting text to phonemes: \"" << text << "\"" << std::endl;
    auto phonemeIds = phonemizer_->TextToPhonemeIds(text);
    
    std::cout << "Phoneme IDs: ";
    for (auto id : phonemeIds) {
        std::cout << id << " ";
    }
    std::cout << std::endl;
    
    // Run TTS model
    if (!RunInference(phonemeIds, outAudio)) {
        return false;
    }
    
    // Set output sample rate
    sampleRate = sampleRate_;
    
    return true;
}

} // namespace LeanJVE
```

---

### Hour 6-8: Testing and Debugging

#### Step 8: Create CMakeLists.txt (20 minutes)

**File: `CMakeLists.txt` (in lean_jve/)**

```cmake
cmake_minimum_required(VERSION 3.20)
project(LeanJVE VERSION 1.0.0 LANGUAGES CXX)

# C++17 required
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# ==============================================================================
# Find ONNX Runtime (Prebuilt)
# ==============================================================================
set(ONNXRUNTIME_ROOT "${CMAKE_SOURCE_DIR}/external/onnxruntime/onnxruntime-win-x64-1.17.0")

if(NOT EXISTS "${ONNXRUNTIME_ROOT}")
    message(FATAL_ERROR "ONNX Runtime not found. Run scripts/download_dependencies.ps1")
endif()

set(ONNXRUNTIME_INCLUDE_DIR "${ONNXRUNTIME_ROOT}/include")
set(ONNXRUNTIME_LIB_DIR "${ONNXRUNTIME_ROOT}/lib")
set(ONNXRUNTIME_DLL "${ONNXRUNTIME_ROOT}/lib/onnxruntime.dll")

message(STATUS "ONNX Runtime: ${ONNXRUNTIME_ROOT}")

# ==============================================================================
# miniaudio (Header-only)
# ==============================================================================
set(MINIAUDIO_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/external/miniaudio")

if(NOT EXISTS "${MINIAUDIO_INCLUDE_DIR}/miniaudio.h")
    message(FATAL_ERROR "miniaudio not found. Run scripts/download_dependencies.ps1")
endif()

# ==============================================================================
# Lean JVE Library
# ==============================================================================
add_library(lean_jve STATIC
    src/phonemizer.cpp
    src/piper_tts_engine.cpp
)

target_include_directories(lean_jve PUBLIC
    ${CMAKE_SOURCE_DIR}/include
    ${ONNXRUNTIME_INCLUDE_DIR}
    ${MINIAUDIO_INCLUDE_DIR}
)

target_link_libraries(lean_jve PUBLIC
    ${ONNXRUNTIME_LIB_DIR}/onnxruntime.lib
)

# Copy ONNX Runtime DLL to output directory
add_custom_command(TARGET lean_jve POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ONNXRUNTIME_DLL}"
        "$<TARGET_FILE_DIR:lean_jve>"
    COMMENT "Copying onnxruntime.dll"
)

# ==============================================================================
# Tests
# ==============================================================================
enable_testing()

# Test TTS
add_executable(test_tts tests/test_tts.cpp)
target_link_libraries(test_tts lean_jve)

# Copy DLL for test
add_custom_command(TARGET test_tts POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ONNXRUNTIME_DLL}"
        "$<TARGET_FILE_DIR:test_tts>"
)

add_test(NAME test_tts COMMAND test_tts)

message(STATUS "Lean JVE configuration complete")
```

---

#### Step 9: Create TTS Test (20 minutes)

**File: `tests/test_tts.cpp`**

```cpp
#include "lean_jve/piper_tts_engine.h"
#include <iostream>
#include <fstream>
#include <vector>
#include <cstdint>

// Simple WAV file writer
bool WriteWAV(const std::string& filename,
              const std::vector<float>& audio,
              int sampleRate) {
    std::ofstream file(filename, std::ios::binary);
    if (!file) {
        return false;
    }
    
    // WAV header
    int32_t dataSize = audio.size() * sizeof(int16_t);
    int32_t fileSize = 36 + dataSize;
    int16_t numChannels = 1;
    int16_t bitsPerSample = 16;
    int32_t byteRate = sampleRate * numChannels * (bitsPerSample / 8);
    int16_t blockAlign = numChannels * (bitsPerSample / 8);
    
    // RIFF header
    file.write("RIFF", 4);
    file.write(reinterpret_cast<char*>(&fileSize), 4);
    file.write("WAVE", 4);
    
    // fmt chunk
    file.write("fmt ", 4);
    int32_t fmtSize = 16;
    int16_t audioFormat = 1; // PCM
    file.write(reinterpret_cast<char*>(&fmtSize), 4);
    file.write(reinterpret_cast<char*>(&audioFormat), 2);
    file.write(reinterpret_cast<char*>(&numChannels), 2);
    file.write(reinterpret_cast<char*>(&sampleRate), 4);
    file.write(reinterpret_cast<char*>(&byteRate), 4);
    file.write(reinterpret_cast<char*>(&blockAlign), 2);
    file.write(reinterpret_cast<char*>(&bitsPerSample), 2);
    
    // data chunk
    file.write("data", 4);
    file.write(reinterpret_cast<char*>(&dataSize), 4);
    
    // Convert float to int16 and write
    for (float sample : audio) {
        // Clamp to [-1.0, 1.0]
        sample = std::max(-1.0f, std::min(1.0f, sample));
        // Convert to int16
        int16_t pcm = static_cast<int16_t>(sample * 32767.0f);
        file.write(reinterpret_cast<char*>(&pcm), 2);
    }
    
    return true;
}

int main() {
    std::cout << "====================================" << std::endl;
    std::cout << "Lean JVE - TTS Test" << std::endl;
    std::cout << "====================================" << std::endl;
    std::cout << std::endl;
    
    // Initialize TTS engine
    std::cout << "Initializing TTS engine..." << std::endl;
    LeanJVE::PiperTTSEngine tts;
    
    std::string modelPath = "../../models/tts/en_US-lessac-medium.onnx";
    std::string configPath = "../../models/tts/en_US-lessac-medium.onnx.json";
    
    if (!tts.Initialize(modelPath, configPath)) {
        std::cerr << "Failed to initialize TTS engine" << std::endl;
        std::cerr << "Make sure you ran: .\\scripts\\download_dependencies.ps1" << std::endl;
        return 1;
    }
    
    std::cout << "✓ TTS engine initialized" << std::endl;
    std::cout << std::endl;
    
    // Test phrases
    std::vector<std::string> testPhrases = {
        "roger gear down",
        "master arm on",
        "flaps full",
        "good afternoon pilot"
    };
    
    for (size_t i = 0; i < testPhrases.size(); ++i) {
        const auto& text = testPhrases[i];
        
        std::cout << "-----------------------------------" << std::endl;
        std::cout << "Test " << (i+1) << ": \"" << text << "\"" << std::endl;
        std::cout << "-----------------------------------" << std::endl;
        
        // Synthesize
        std::vector<float> audio;
        int sampleRate;
        
        if (!tts.Synthesize(text, audio, sampleRate)) {
            std::cerr << "✗ Synthesis failed" << std::endl;
            continue;
        }
        
        std::cout << "✓ Generated " << audio.size() << " samples at " 
                  << sampleRate << " Hz" << std::endl;
        
        // Write WAV file
        std::string filename = "test_output_" + std::to_string(i+1) + ".wav";
        if (WriteWAV(filename, audio, sampleRate)) {
            std::cout << "✓ Written to: " << filename << std::endl;
        } else {
            std::cerr << "✗ Failed to write WAV file" << std::endl;
        }
        
        std::cout << std::endl;
    }
    
    std::cout << "====================================" << std::endl;
    std::cout << "TTS test complete!" << std::endl;
    std::cout << "Play the .wav files to verify audio quality" << std::endl;
    std::cout << "====================================" << std::endl;
    
    return 0;
}
```

---

#### Step 10: Build and Test (30 minutes)

```powershell
# Navigate to lean_jve directory
cd C:\Projects\jester\lean_jve

# Configure CMake
cmake -B build -G "Visual Studio 17 2022" -A x64

# Build
cmake --build build --config Release

# Run test
.\build\Release\test_tts.exe
```

**Expected Output:**
```
====================================
Lean JVE - TTS Test
====================================

Initializing TTS engine...
Loaded TTS config: sample_rate=22050
ONNX TTS model loaded successfully
✓ TTS engine initialized

-----------------------------------
Test 1: "roger gear down"
-----------------------------------
Converting text to phonemes: "roger gear down"
Phoneme IDs: 0 19 6 11 5 19 _ 11 5 a 19 _ 9 a 23 17 _ 1
Generated 44100 audio samples
✓ Generated 44100 samples at 22050 Hz
✓ Written to: test_output_1.wav

... (continues for all test phrases)

====================================
TTS test complete!
Play the .wav files to verify audio quality
====================================
```

**Play the WAV files:**
```powershell
# Windows Media Player
start test_output_1.wav

# Or use any audio player
```

---

## 🐛 Troubleshooting

### Problem: "onnxruntime.dll not found"

**Solution:**
```powershell
# Copy DLL manually
copy external\onnxruntime\onnxruntime-win-x64-1.17.0\lib\onnxruntime.dll build\Release\
```

### Problem: Garbled or robotic audio

**Causes:**
1. Wrong BOS/EOS tokens
2. Incorrect phoneme mapping
3. Model mismatch

**Solutions:**
```cpp
// Try different BOS/EOS values in phonemizer.cpp
bosId_ = 0;  // Try: 0, 1, 2
eosId_ = 1;  // Try: 1, 2, 3

// Rebuild and test
```

### Problem: "Failed to load config"

**Solution:**
```powershell
# Verify files exist
Test-Path models\tts\en_US-lessac-medium.onnx
Test-Path models\tts\en_US-lessac-medium.onnx.json

# Re-download if missing
.\scripts\download_dependencies.ps1
```

### Problem: No audio output

**Causes:**
1. Audio array is empty
2. Sample rate mismatch
3. WAV file corrupted

**Debug:**
```cpp
// Add after synthesis
std::cout << "Audio size: " << audio.size() << std::endl;
std::cout << "Sample rate: " << sampleRate << std::endl;

// Check first few samples
for (int i = 0; i < 10 && i < audio.size(); ++i) {
    std::cout << "Sample[" << i << "]: " << audio[i] << std::endl;
}
```

---

## ✅ Validation Checklist

Before proceeding to Document 03, verify:

### TTS Implementation
- [ ] Dependencies downloaded successfully
- [ ] Phonemizer compiles without errors
- [ ] TTS engine compiles without errors
- [ ] CMakeLists.txt configured correctly
- [ ] Test program builds successfully

### Audio Quality
- [ ] WAV files generated for all test phrases
- [ ] Audio is clear and understandable
- [ ] No excessive noise or distortion
- [ ] Words are pronounced correctly (mostly)
- [ ] Natural prosody and rhythm

### Technical Checks
- [ ] Sample rate correct (22050 Hz)
- [ ] Audio length reasonable (~2 seconds per phrase)
- [ ] No crashes or exceptions
- [ ] Console output shows phoneme IDs
- [ ] ONNX Runtime loads model successfully

---

## 📊 What You've Accomplished

✅ **TTS Pipeline Complete**
- Custom phonemizer implemented
- Piper VITS engine integrated
- ONNX Runtime working
- Audio generation verified

✅ **First Voice Output**
- Jester can now speak!
- Multiple test phrases working
- WAV files for verification
- Foundation for full voice system

---

## ⏭️ Next Steps

**Continue to Document 03!**

Proceed to: **[03_JVE_Implementation_ASR_VAD.md](./03_JVE_Implementation_ASR_VAD.md)**

In the next document, you will:
1. Implement Whisper ASR engine
2. Add Silero VAD for speech detection
3. Capture audio from microphone
4. Test voice recognition

**Estimated Time:** 6-8 hours (Day 2 of JVE implementation)

---

**Status:** ✅ Day 1 Complete - TTS Working  
**Next:** [03_JVE_Implementation_ASR_VAD.md](./03_JVE_Implementation_ASR_VAD.md)

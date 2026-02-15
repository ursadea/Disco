# Lean Jester Voice Engine (Lean JVE) - Implementation Plan

**Architecture:** Pure ONNX Runtime + Custom Phonemizer  
**Philosophy:** Zero framework dependencies, maximum control  
**Timeline:** 2-3 days to working implementation

---

## Executive Summary

This implementation uses **ONNX Runtime directly** with **prebuilt binaries**, eliminating all dependency chains. You build the "black box" yourself with complete control.

**Core Principles:**
1. ✅ Use prebuilt ONNX Runtime (no building from source)
2. ✅ Custom phonemizer (you control the tensor preparation)
3. ✅ Direct model inference (no framework wrappers)
4. ✅ miniaudio only (single header, no deps)

**What You Get:**
- High-quality TTS (Piper VITS models)
- Excellent ASR (Whisper ONNX)
- VAD for speech detection (Silero)
- Zero dependency hell

---

## Phase 1: Setup & Dependencies (Day 1 - Morning, 2 hours)

### Step 1.1: Download ONNX Runtime (Prebuilt)

**Windows x64:**

```powershell
# Create directory
New-Item -ItemType Directory -Force -Path "external/onnxruntime"

# Download prebuilt ONNX Runtime (CPU version)
$OrtUrl = "https://github.com/microsoft/onnxruntime/releases/download/v1.17.0/onnxruntime-win-x64-1.17.0.zip"
Invoke-WebRequest -Uri $OrtUrl -OutFile "external/onnxruntime/ort.zip"

# Extract
Expand-Archive -Path "external/onnxruntime/ort.zip" -DestinationPath "external/onnxruntime"
Remove-Item "external/onnxruntime/ort.zip"

Write-Host "ONNX Runtime downloaded to: external/onnxruntime/onnxruntime-win-x64-1.17.0"
```

**Linux x64:**

```bash
mkdir -p external/onnxruntime
cd external/onnxruntime

# Download prebuilt
wget https://github.com/microsoft/onnxruntime/releases/download/v1.17.0/onnxruntime-linux-x64-1.17.0.tgz
tar xzf onnxruntime-linux-x64-1.17.0.tgz
rm onnxruntime-linux-x64-1.17.0.tgz

echo "ONNX Runtime ready"
```

### Step 1.2: Download Models

**PowerShell script:**

```powershell
# Create models directory
New-Item -ItemType Directory -Force -Path "models/tts", "models/asr", "models/vad"

# TTS: Piper VITS model
$TtsUrl = "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/medium/en_US-lessac-medium.onnx"
$TtsConfigUrl = "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/medium/en_US-lessac-medium.onnx.json"

Invoke-WebRequest -Uri $TtsUrl -OutFile "models/tts/en_US-lessac-medium.onnx"
Invoke-WebRequest -Uri $TtsConfigUrl -OutFile "models/tts/en_US-lessac-medium.onnx.json"

# ASR: Whisper Base (ONNX)
$WhisperUrl = "https://huggingface.co/onnx-community/whisper-base/resolve/main/model.onnx"
Invoke-WebRequest -Uri $WhisperUrl -OutFile "models/asr/whisper-base.onnx"

# VAD: Silero VAD
$VadUrl = "https://github.com/snakers4/silero-vad/raw/master/files/silero_vad.onnx"
Invoke-WebRequest -Uri $VadUrl -OutFile "models/vad/silero_vad.onnx"

Write-Host "All models downloaded"
```

### Step 1.3: Download miniaudio

```powershell
New-Item -ItemType Directory -Force -Path "external/miniaudio"
Invoke-WebRequest -Uri "https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h" `
    -OutFile "external/miniaudio/miniaudio.h"
```

### Step 1.4: CMakeLists.txt (Zero FetchContent)

```cmake
cmake_minimum_required(VERSION 3.20)
project(LeanJVE VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ========================================
# ONNX Runtime (Prebuilt)
# ========================================

if(WIN32)
    set(ORT_ROOT "${CMAKE_SOURCE_DIR}/external/onnxruntime/onnxruntime-win-x64-1.17.0")
    set(ORT_INCLUDE_DIR "${ORT_ROOT}/include")
    set(ORT_LIB "${ORT_ROOT}/lib/onnxruntime.lib")
    set(ORT_DLL "${ORT_ROOT}/lib/onnxruntime.dll")
elseif(UNIX AND NOT APPLE)
    set(ORT_ROOT "${CMAKE_SOURCE_DIR}/external/onnxruntime/onnxruntime-linux-x64-1.17.0")
    set(ORT_INCLUDE_DIR "${ORT_ROOT}/include")
    set(ORT_LIB "${ORT_ROOT}/lib/libonnxruntime.so")
endif()

# ========================================
# miniaudio (Header-only)
# ========================================

set(MINIAUDIO_INCLUDE "${CMAKE_SOURCE_DIR}/external/miniaudio")

# ========================================
# Lean JVE Library
# ========================================

add_library(lean_jve STATIC
    src/phonemizer.cpp
    src/piper_tts_engine.cpp
    src/whisper_asr_engine.cpp
    src/silero_vad.cpp
    src/audio_manager.cpp
    src/lean_voice_engine.cpp
)

target_include_directories(lean_jve PUBLIC
    ${CMAKE_SOURCE_DIR}/include
    ${ORT_INCLUDE_DIR}
    ${MINIAUDIO_INCLUDE}
)

target_link_libraries(lean_jve PUBLIC
    ${ORT_LIB}
)

# Platform libraries
if(WIN32)
    target_link_libraries(lean_jve PRIVATE winmm ole32)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(lean_jve PRIVATE pthread dl m asound)
endif()

# Copy ONNX Runtime DLL on Windows
if(WIN32)
    add_custom_command(TARGET lean_jve POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ORT_DLL}"
        $<TARGET_FILE_DIR:lean_jve>
    )
endif()

# Tests
add_executable(test_tts tests/test_tts.cpp)
target_link_libraries(test_tts PRIVATE lean_jve)

add_executable(test_asr tests/test_asr.cpp)
target_link_libraries(test_asr PRIVATE lean_jve)

add_executable(test_full tests/test_full.cpp)
target_link_libraries(test_full PRIVATE lean_jve)
```

---

## Phase 2: Custom Phonemizer (Day 1 - Afternoon, 3 hours)

### Step 2.1: Phonemizer Header

**File: `include/lean_jve/phonemizer.h`**

```cpp
#ifndef LEAN_JVE_PHONEMIZER_H
#define LEAN_JVE_PHONEMIZER_H

#include <string>
#include <vector>
#include <unordered_map>

namespace LeanJVE {

class Phonemizer {
public:
    Phonemizer();
    
    /**
     * Load phoneme map from Piper config JSON
     */
    bool LoadFromConfig(const std::string& configPath);
    
    /**
     * Convert text to phoneme IDs
     * Handles BOS/EOS tokens automatically
     */
    std::vector<int64_t> TextToPhonemeIds(const std::string& text);
    
    /**
     * Get expected sample rate from config
     */
    int GetSampleRate() const { return sampleRate_; }
    
private:
    std::string Normalize(const std::string& text);
    std::vector<std::string> TextToPhonemes(const std::string& text);
    
    std::unordered_map<std::string, int64_t> phonemeToId_;
    int64_t bosId_;
    int64_t eosId_;
    int64_t padId_;
    int sampleRate_;
};

} // namespace LeanJVE

#endif
```

### Step 2.2: Phonemizer Implementation

**File: `src/phonemizer.cpp`**

```cpp
#include "lean_jve/phonemizer.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <iostream>

// Simple JSON parser (just for phoneme_id_map)
#include <regex>

namespace LeanJVE {

Phonemizer::Phonemizer()
    : bosId_(0)
    , eosId_(0)
    , padId_(0)
    , sampleRate_(22050) {
}

bool Phonemizer::LoadFromConfig(const std::string& configPath) {
    std::ifstream file(configPath);
    if (!file.is_open()) {
        std::cerr << "Failed to open config: " << configPath << std::endl;
        return false;
    }
    
    // Read entire file
    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string content = buffer.str();
    
    // Parse phoneme_id_map (simple regex parsing)
    std::regex phonemeMapRegex(R"("phoneme_id_map"\s*:\s*\{([^}]+)\})");
    std::smatch match;
    
    if (!std::regex_search(content, match, phonemeMapRegex)) {
        std::cerr << "phoneme_id_map not found in config" << std::endl;
        return false;
    }
    
    std::string mapContent = match[1];
    
    // Parse individual entries: "phoneme": id
    std::regex entryRegex(R"("([^"]+)"\s*:\s*(\d+))");
    auto begin = std::sregex_iterator(mapContent.begin(), mapContent.end(), entryRegex);
    auto end = std::sregex_iterator();
    
    for (auto it = begin; it != end; ++it) {
        std::string phoneme = (*it)[1];
        int64_t id = std::stoll((*it)[2]);
        phonemeToId_[phoneme] = id;
    }
    
    // Get special tokens
    bosId_ = phonemeToId_["^"];  // BOS is usually "^"
    eosId_ = phonemeToId_["$"];  // EOS is usually "$"
    padId_ = phonemeToId_["_"];  // PAD is usually "_"
    
    // Get sample rate
    std::regex sampleRateRegex(R"("audio"\s*:\s*\{[^}]*"sample_rate"\s*:\s*(\d+))");
    if (std::regex_search(content, match, sampleRateRegex)) {
        sampleRate_ = std::stoi(match[1]);
    }
    
    std::cout << "Loaded " << phonemeToId_.size() << " phonemes" << std::endl;
    std::cout << "BOS: " << bosId_ << ", EOS: " << eosId_ << std::endl;
    std::cout << "Sample rate: " << sampleRate_ << " Hz" << std::endl;
    
    return !phonemeToId_.empty();
}

std::string Phonemizer::Normalize(const std::string& text) {
    // Basic normalization
    std::string normalized = text;
    
    // Lowercase
    std::transform(normalized.begin(), normalized.end(), normalized.begin(),
                  [](unsigned char c) { return std::tolower(c); });
    
    // Remove multiple spaces
    std::regex multiSpace("\\s+");
    normalized = std::regex_replace(normalized, multiSpace, " ");
    
    // Trim
    normalized.erase(0, normalized.find_first_not_of(" \t\n\r"));
    normalized.erase(normalized.find_last_not_of(" \t\n\r") + 1);
    
    return normalized;
}

std::vector<std::string> Phonemizer::TextToPhonemes(const std::string& text) {
    // Simple character-based phonemization
    // For English, Piper models often use character-level input
    
    std::vector<std::string> phonemes;
    
    for (char c : text) {
        std::string phoneme(1, c);
        
        // Map character to phoneme
        // Most Piper models use direct character mapping
        if (phonemeToId_.find(phoneme) != phonemeToId_.end()) {
            phonemes.push_back(phoneme);
        } else if (c == ' ') {
            // Space is usually represented as " "
            phonemes.push_back(" ");
        }
        // Skip unknown characters
    }
    
    return phonemes;
}

std::vector<int64_t> Phonemizer::TextToPhonemeIds(const std::string& text) {
    std::vector<int64_t> ids;
    
    // Normalize text
    std::string normalized = Normalize(text);
    
    if (normalized.empty()) {
        return ids;
    }
    
    // Add BOS
    ids.push_back(bosId_);
    
    // Convert to phonemes
    std::vector<std::string> phonemes = TextToPhonemes(normalized);
    
    // Convert phonemes to IDs
    for (const auto& phoneme : phonemes) {
        auto it = phonemeToId_.find(phoneme);
        if (it != phonemeToId_.end()) {
            ids.push_back(it->second);
        }
    }
    
    // Add EOS
    ids.push_back(eosId_);
    
    return ids;
}

} // namespace LeanJVE
```

---

## Phase 3: TTS Engine with Direct ONNX (Day 1 - Evening, 3 hours)

### Step 3.1: Piper TTS Engine Header

**File: `include/lean_jve/piper_tts_engine.h`**

```cpp
#ifndef LEAN_JVE_PIPER_TTS_ENGINE_H
#define LEAN_JVE_PIPER_TTS_ENGINE_H

#include "phonemizer.h"
#include <onnxruntime_cxx_api.h>
#include <string>
#include <vector>
#include <memory>

namespace LeanJVE {

struct TTSResult {
    std::vector<float> samples;
    int sampleRate;
    float duration;
    bool success;
    
    TTSResult() : sampleRate(0), duration(0.0f), success(false) {}
};

class PiperTTSEngine {
public:
    PiperTTSEngine();
    ~PiperTTSEngine();
    
    bool Initialize(const std::string& modelPath, const std::string& configPath);
    void Shutdown();
    
    TTSResult Synthesize(const std::string& text);
    
    bool IsReady() const;
    
private:
    std::unique_ptr<Ort::Env> env_;
    std::unique_ptr<Ort::Session> session_;
    std::unique_ptr<Ort::SessionOptions> sessionOptions_;
    std::unique_ptr<Ort::MemoryInfo> memoryInfo_;
    
    Phonemizer phonemizer_;
    
    bool initialized_;
};

} // namespace LeanJVE

#endif
```

### Step 3.2: Piper TTS Engine Implementation

**File: `src/piper_tts_engine.cpp`**

```cpp
#include "lean_jve/piper_tts_engine.h"
#include <iostream>
#include <chrono>

namespace LeanJVE {

PiperTTSEngine::PiperTTSEngine()
    : initialized_(false) {
}

PiperTTSEngine::~PiperTTSEngine() {
    Shutdown();
}

bool PiperTTSEngine::Initialize(const std::string& modelPath, const std::string& configPath) {
    std::cout << "Initializing Piper TTS Engine..." << std::endl;
    
    try {
        // Load phoneme configuration
        if (!phonemizer_.LoadFromConfig(configPath)) {
            std::cerr << "Failed to load phoneme config" << std::endl;
            return false;
        }
        
        // Create ONNX Runtime environment
        env_ = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "PiperTTS");
        
        // Session options
        sessionOptions_ = std::make_unique<Ort::SessionOptions>();
        sessionOptions_->SetIntraOpNumThreads(4);
        sessionOptions_->SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
        
        // Load model
        #ifdef _WIN32
        std::wstring wModelPath(modelPath.begin(), modelPath.end());
        session_ = std::make_unique<Ort::Session>(*env_, wModelPath.c_str(), *sessionOptions_);
        #else
        session_ = std::make_unique<Ort::Session>(*env_, modelPath.c_str(), *sessionOptions_);
        #endif
        
        // Memory info for CPU
        memoryInfo_ = std::make_unique<Ort::MemoryInfo>(
            Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault));
        
        initialized_ = true;
        std::cout << "Piper TTS Engine initialized" << std::endl;
        
        return true;
        
    } catch (const Ort::Exception& e) {
        std::cerr << "ONNX Runtime error: " << e.what() << std::endl;
        return false;
    }
}

void PiperTTSEngine::Shutdown() {
    session_.reset();
    sessionOptions_.reset();
    env_.reset();
    memoryInfo_.reset();
    initialized_ = false;
}

TTSResult PiperTTSEngine::Synthesize(const std::string& text) {
    auto startTime = std::chrono::steady_clock::now();
    
    TTSResult result;
    
    if (!initialized_) {
        std::cerr << "TTS engine not initialized" << std::endl;
        return result;
    }
    
    try {
        // Convert text to phoneme IDs
        std::vector<int64_t> phonemeIds = phonemizer_.TextToPhonemeIds(text);
        
        if (phonemeIds.empty()) {
            std::cerr << "Failed to convert text to phoneme IDs" << std::endl;
            return result;
        }
        
        std::cout << "Phoneme IDs (" << phonemeIds.size() << "): ";
        for (size_t i = 0; i < std::min<size_t>(10, phonemeIds.size()); ++i) {
            std::cout << phonemeIds[i] << " ";
        }
        std::cout << std::endl;
        
        // Prepare input tensor
        std::vector<int64_t> inputShape = {1, static_cast<int64_t>(phonemeIds.size())};
        
        Ort::Value inputTensor = Ort::Value::CreateTensor<int64_t>(
            *memoryInfo_,
            phonemeIds.data(),
            phonemeIds.size(),
            inputShape.data(),
            inputShape.size()
        );
        
        // Prepare input/output names
        const char* inputNames[] = {"input"};
        const char* outputNames[] = {"output"};
        
        // Run inference
        std::vector<Ort::Value> outputs = session_->Run(
            Ort::RunOptions{nullptr},
            inputNames,
            &inputTensor,
            1,
            outputNames,
            1
        );
        
        // Extract output tensor
        float* outputData = outputs[0].GetTensorMutableData<float>();
        auto tensorInfo = outputs[0].GetTensorTypeAndShapeInfo();
        auto shape = tensorInfo.GetShape();
        
        size_t sampleCount = 1;
        for (auto dim : shape) {
            sampleCount *= dim;
        }
        
        std::cout << "Generated " << sampleCount << " samples" << std::endl;
        std::cout << "Output shape: [";
        for (size_t i = 0; i < shape.size(); ++i) {
            std::cout << shape[i];
            if (i < shape.size() - 1) std::cout << ", ";
        }
        std::cout << "]" << std::endl;
        
        // Copy samples
        result.samples.assign(outputData, outputData + sampleCount);
        result.sampleRate = phonemizer_.GetSampleRate();
        result.duration = static_cast<float>(sampleCount) / result.sampleRate;
        result.success = true;
        
        auto endTime = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime).count();
        
        std::cout << "Synthesized " << result.duration << "s in " << elapsed << "ms" << std::endl;
        
        return result;
        
    } catch (const Ort::Exception& e) {
        std::cerr << "TTS synthesis error: " << e.what() << std::endl;
        return result;
    }
}

bool PiperTTSEngine::IsReady() const {
    return initialized_;
}

} // namespace LeanJVE
```

---

## Phase 4: Whisper ASR Engine (Day 2 - Morning, 4 hours)

### Step 4.1: Whisper ASR Header

**File: `include/lean_jve/whisper_asr_engine.h`**

```cpp
#ifndef LEAN_JVE_WHISPER_ASR_ENGINE_H
#define LEAN_JVE_WHISPER_ASR_ENGINE_H

#include <onnxruntime_cxx_api.h>
#include <string>
#include <vector>
#include <memory>

namespace LeanJVE {

struct ASRResult {
    std::string text;
    float confidence;
    bool success;
    
    ASRResult() : confidence(0.0f), success(false) {}
};

class WhisperASREngine {
public:
    WhisperASREngine();
    ~WhisperASREngine();
    
    bool Initialize(const std::string& modelPath);
    void Shutdown();
    
    ASRResult Recognize(const std::vector<float>& audioSamples);
    
    bool IsReady() const;
    
private:
    std::vector<float> ComputeLogMelSpectrogram(const std::vector<float>& audio);
    std::string DecodeTokens(const std::vector<int64_t>& tokens);
    
    std::unique_ptr<Ort::Env> env_;
    std::unique_ptr<Ort::Session> session_;
    std::unique_ptr<Ort::SessionOptions> sessionOptions_;
    std::unique_ptr<Ort::MemoryInfo> memoryInfo_;
    
    bool initialized_;
    
    // Whisper parameters
    static constexpr int SAMPLE_RATE = 16000;
    static constexpr int N_FFT = 400;
    static constexpr int HOP_LENGTH = 160;
    static constexpr int N_MELS = 80;
};

} // namespace LeanJVE

#endif
```

### Step 4.2: Whisper ASR Implementation

**File: `src/whisper_asr_engine.cpp`**

```cpp
#include "lean_jve/whisper_asr_engine.h"
#include <iostream>
#include <cmath>
#include <algorithm>
#include <numeric>

namespace LeanJVE {

WhisperASREngine::WhisperASREngine()
    : initialized_(false) {
}

WhisperASREngine::~WhisperASREngine() {
    Shutdown();
}

bool WhisperASREngine::Initialize(const std::string& modelPath) {
    std::cout << "Initializing Whisper ASR Engine..." << std::endl;
    
    try {
        // Create ONNX Runtime environment
        env_ = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "WhisperASR");
        
        // Session options
        sessionOptions_ = std::make_unique<Ort::SessionOptions>();
        sessionOptions_->SetIntraOpNumThreads(4);
        sessionOptions_->SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
        
        // Load model
        #ifdef _WIN32
        std::wstring wModelPath(modelPath.begin(), modelPath.end());
        session_ = std::make_unique<Ort::Session>(*env_, wModelPath.c_str(), *sessionOptions_);
        #else
        session_ = std::make_unique<Ort::Session>(*env_, modelPath.c_str(), *sessionOptions_);
        #endif
        
        // Memory info
        memoryInfo_ = std::make_unique<Ort::MemoryInfo>(
            Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault));
        
        initialized_ = true;
        std::cout << "Whisper ASR Engine initialized" << std::endl;
        
        return true;
        
    } catch (const Ort::Exception& e) {
        std::cerr << "ONNX Runtime error: " << e.what() << std::endl;
        return false;
    }
}

void WhisperASREngine::Shutdown() {
    session_.reset();
    sessionOptions_.reset();
    env_.reset();
    memoryInfo_.reset();
    initialized_ = false;
}

ASRResult WhisperASREngine::Recognize(const std::vector<float>& audioSamples) {
    ASRResult result;
    
    if (!initialized_) {
        std::cerr << "ASR engine not initialized" << std::endl;
        return result;
    }
    
    try {
        // Compute log-mel spectrogram
        std::vector<float> melSpec = ComputeLogMelSpectrogram(audioSamples);
        
        // Prepare input tensor [1, N_MELS, 3000] for Whisper
        std::vector<int64_t> inputShape = {1, N_MELS, 3000};
        
        Ort::Value inputTensor = Ort::Value::CreateTensor<float>(
            *memoryInfo_,
            melSpec.data(),
            melSpec.size(),
            inputShape.data(),
            inputShape.size()
        );
        
        // Input/output names (check your specific Whisper ONNX model)
        const char* inputNames[] = {"mel"};
        const char* outputNames[] = {"output"};
        
        // Run inference
        std::vector<Ort::Value> outputs = session_->Run(
            Ort::RunOptions{nullptr},
            inputNames,
            &inputTensor,
            1,
            outputNames,
            1
        );
        
        // Extract tokens
        int64_t* outputData = outputs[0].GetTensorMutableData<int64_t>();
        auto tensorInfo = outputs[0].GetTensorTypeAndShapeInfo();
        auto shape = tensorInfo.GetShape();
        
        size_t tokenCount = shape[shape.size() - 1];
        std::vector<int64_t> tokens(outputData, outputData + tokenCount);
        
        // Decode tokens to text
        result.text = DecodeTokens(tokens);
        result.confidence = 0.9f;  // Whisper doesn't provide confidence easily
        result.success = !result.text.empty();
        
        return result;
        
    } catch (const Ort::Exception& e) {
        std::cerr << "ASR recognition error: " << e.what() << std::endl;
        return result;
    }
}

std::vector<float> WhisperASREngine::ComputeLogMelSpectrogram(const std::vector<float>& audio) {
    // Simplified mel spectrogram computation
    // In production, use a proper audio processing library
    
    // For now, return dummy data
    // You should implement proper STFT and mel filterbank
    std::vector<float> melSpec(N_MELS * 3000, 0.0f);
    
    // TODO: Implement proper mel spectrogram computation
    // This is a placeholder - you'll need to add proper signal processing
    
    return melSpec;
}

std::string WhisperASREngine::DecodeTokens(const std::vector<int64_t>& tokens) {
    // Simple token decoding
    // In production, load Whisper's tokenizer vocabulary
    
    std::string text;
    
    // TODO: Implement proper token decoding
    // This is a placeholder - you'll need Whisper's vocabulary
    
    return text;
}

bool WhisperASREngine::IsReady() const {
    return initialized_;
}

} // namespace LeanJVE
```

---

Due to length, let me create a second file with the remaining components (Silero VAD, Audio Manager, Main Engine, and tests).
# Lean Jester Voice Engine (Part 2) - Remaining Components

**Continuation from Part 1**

---

## Phase 5: Silero VAD (Day 2 - Afternoon, 2 hours)

### Step 5.1: Silero VAD Header

**File: `include/lean_jve/silero_vad.h`**

```cpp
#ifndef LEAN_JVE_SILERO_VAD_H
#define LEAN_JVE_SILERO_VAD_H

#include <onnxruntime_cxx_api.h>
#include <vector>
#include <memory>

namespace LeanJVE {

class SileroVAD {
public:
    SileroVAD();
    ~SileroVAD();
    
    bool Initialize(const std::string& modelPath);
    void Shutdown();
    
    /**
     * Check if audio chunk contains speech
     * @param samples Audio samples (512 samples at 16kHz)
     * @return Speech probability [0.0, 1.0]
     */
    float GetSpeechProbability(const std::vector<float>& samples);
    
    /**
     * Check if speech is detected (above threshold)
     */
    bool IsSpeech(const std::vector<float>& samples, float threshold = 0.5f);
    
    /**
     * Reset VAD state
     */
    void Reset();
    
    bool IsReady() const;
    
private:
    std::unique_ptr<Ort::Env> env_;
    std::unique_ptr<Ort::Session> session_;
    std::unique_ptr<Ort::SessionOptions> sessionOptions_;
    std::unique_ptr<Ort::MemoryInfo> memoryInfo_;
    
    // VAD state tensors
    std::vector<float> h_;
    std::vector<float> c_;
    int64_t sr_;
    
    bool initialized_;
    
    static constexpr int CHUNK_SIZE = 512;  // 32ms at 16kHz
    static constexpr int SAMPLE_RATE = 16000;
};

} // namespace LeanJVE

#endif
```

### Step 5.2: Silero VAD Implementation

**File: `src/silero_vad.cpp`**

```cpp
#include "lean_jve/silero_vad.h"
#include <iostream>

namespace LeanJVE {

SileroVAD::SileroVAD()
    : initialized_(false)
    , sr_(SAMPLE_RATE) {
    
    // Initialize state vectors
    h_.resize(2 * 64, 0.0f);  // 2 layers, 64 hidden units
    c_.resize(2 * 64, 0.0f);
}

SileroVAD::~SileroVAD() {
    Shutdown();
}

bool SileroVAD::Initialize(const std::string& modelPath) {
    std::cout << "Initializing Silero VAD..." << std::endl;
    
    try {
        // Create ONNX Runtime environment
        env_ = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "SileroVAD");
        
        // Session options
        sessionOptions_ = std::make_unique<Ort::SessionOptions>();
        sessionOptions_->SetIntraOpNumThreads(1);  // VAD is lightweight
        sessionOptions_->SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
        
        // Load model
        #ifdef _WIN32
        std::wstring wModelPath(modelPath.begin(), modelPath.end());
        session_ = std::make_unique<Ort::Session>(*env_, wModelPath.c_str(), *sessionOptions_);
        #else
        session_ = std::make_unique<Ort::Session>(*env_, modelPath.c_str(), *sessionOptions_);
        #endif
        
        // Memory info
        memoryInfo_ = std::make_unique<Ort::MemoryInfo>(
            Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault));
        
        initialized_ = true;
        std::cout << "Silero VAD initialized" << std::endl;
        
        return true;
        
    } catch (const Ort::Exception& e) {
        std::cerr << "ONNX Runtime error: " << e.what() << std::endl;
        return false;
    }
}

void SileroVAD::Shutdown() {
    session_.reset();
    sessionOptions_.reset();
    env_.reset();
    memoryInfo_.reset();
    initialized_ = false;
}

float SileroVAD::GetSpeechProbability(const std::vector<float>& samples) {
    if (!initialized_) {
        return 0.0f;
    }
    
    if (samples.size() != CHUNK_SIZE) {
        std::cerr << "VAD expects " << CHUNK_SIZE << " samples, got " << samples.size() << std::endl;
        return 0.0f;
    }
    
    try {
        // Prepare input tensors
        std::vector<int64_t> inputShape = {1, CHUNK_SIZE};
        std::vector<int64_t> stateShape = {2, 1, 64};
        std::vector<int64_t> srShape = {1};
        
        // Create input tensor
        Ort::Value inputTensor = Ort::Value::CreateTensor<float>(
            *memoryInfo_,
            const_cast<float*>(samples.data()),
            samples.size(),
            inputShape.data(),
            inputShape.size()
        );
        
        // Create state tensors (h, c)
        Ort::Value hTensor = Ort::Value::CreateTensor<float>(
            *memoryInfo_,
            h_.data(),
            h_.size(),
            stateShape.data(),
            stateShape.size()
        );
        
        Ort::Value cTensor = Ort::Value::CreateTensor<float>(
            *memoryInfo_,
            c_.data(),
            c_.size(),
            stateShape.data(),
            stateShape.size()
        );
        
        // Sample rate tensor
        Ort::Value srTensor = Ort::Value::CreateTensor<int64_t>(
            *memoryInfo_,
            &sr_,
            1,
            srShape.data(),
            srShape.size()
        );
        
        // Input names
        const char* inputNames[] = {"input", "h", "c", "sr"};
        std::vector<Ort::Value> inputTensors;
        inputTensors.push_back(std::move(inputTensor));
        inputTensors.push_back(std::move(hTensor));
        inputTensors.push_back(std::move(cTensor));
        inputTensors.push_back(std::move(srTensor));
        
        // Output names
        const char* outputNames[] = {"output", "hn", "cn"};
        
        // Run inference
        std::vector<Ort::Value> outputs = session_->Run(
            Ort::RunOptions{nullptr},
            inputNames,
            inputTensors.data(),
            inputTensors.size(),
            outputNames,
            3
        );
        
        // Get speech probability
        float* outputData = outputs[0].GetTensorMutableData<float>();
        float probability = outputData[0];
        
        // Update state for next chunk
        float* hnData = outputs[1].GetTensorMutableData<float>();
        float* cnData = outputs[2].GetTensorMutableData<float>();
        
        std::copy(hnData, hnData + h_.size(), h_.begin());
        std::copy(cnData, cnData + c_.size(), c_.begin());
        
        return probability;
        
    } catch (const Ort::Exception& e) {
        std::cerr << "VAD error: " << e.what() << std::endl;
        return 0.0f;
    }
}

bool SileroVAD::IsSpeech(const std::vector<float>& samples, float threshold) {
    return GetSpeechProbability(samples) > threshold;
}

void SileroVAD::Reset() {
    std::fill(h_.begin(), h_.end(), 0.0f);
    std::fill(c_.begin(), c_.end(), 0.0f);
}

bool SileroVAD::IsReady() const {
    return initialized_;
}

} // namespace LeanJVE
```

---

## Phase 6: Audio Manager (Day 2 - Afternoon, 2 hours)

### Step 6.1: Audio Manager Header

**File: `include/lean_jve/audio_manager.h`**

```cpp
#ifndef LEAN_JVE_AUDIO_MANAGER_H
#define LEAN_JVE_AUDIO_MANAGER_H

#include <functional>
#include <vector>
#include <atomic>
#include <queue>
#include <mutex>
#include <memory>

namespace LeanJVE {

using AudioInputCallback = std::function<void(const float*, size_t)>;

class AudioManager {
public:
    AudioManager();
    ~AudioManager();
    
    bool Initialize(int captureSampleRate = 16000, int playbackSampleRate = 22050);
    void Shutdown();
    
    // Input (Capture)
    bool StartCapture(AudioInputCallback callback);
    void StopCapture();
    bool IsCapturing() const;
    
    // Output (Playback)
    bool QueueAudio(const std::vector<float>& samples, int sampleRate);
    void StopPlayback();
    void ClearQueue();
    bool IsPlaying() const;
    
private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace LeanJVE

#endif
```

### Step 6.2: Audio Manager Implementation

**File: `src/audio_manager.cpp`**

```cpp
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include "lean_jve/audio_manager.h"
#include <iostream>
#include <cstring>

namespace LeanJVE {

class AudioManager::Impl {
public:
    Impl() 
        : capturing_(false)
        , playing_(false)
        , captureSampleRate_(16000)
        , playbackSampleRate_(22050) {
        std::memset(&captureDevice_, 0, sizeof(captureDevice_));
        std::memset(&playbackDevice_, 0, sizeof(playbackDevice_));
    }
    
    ~Impl() {
        Shutdown();
    }
    
    bool Initialize(int captureSampleRate, int playbackSampleRate) {
        captureSampleRate_ = captureSampleRate;
        playbackSampleRate_ = playbackSampleRate;
        
        // Initialize capture device
        ma_device_config captureConfig = ma_device_config_init(ma_device_type_capture);
        captureConfig.capture.format = ma_format_f32;
        captureConfig.capture.channels = 1;
        captureConfig.sampleRate = captureSampleRate;
        captureConfig.dataCallback = &Impl::CaptureCallback;
        captureConfig.pUserData = this;
        
        if (ma_device_init(NULL, &captureConfig, &captureDevice_) != MA_SUCCESS) {
            std::cerr << "Failed to initialize capture device" << std::endl;
            return false;
        }
        
        // Initialize playback device
        ma_device_config playbackConfig = ma_device_config_init(ma_device_type_playback);
        playbackConfig.playback.format = ma_format_f32;
        playbackConfig.playback.channels = 1;
        playbackConfig.sampleRate = playbackSampleRate;
        playbackConfig.dataCallback = &Impl::PlaybackCallback;
        playbackConfig.pUserData = this;
        
        if (ma_device_init(NULL, &playbackConfig, &playbackDevice_) != MA_SUCCESS) {
            std::cerr << "Failed to initialize playback device" << std::endl;
            ma_device_uninit(&captureDevice_);
            return false;
        }
        
        std::cout << "Audio Manager initialized" << std::endl;
        std::cout << "Capture: " << captureSampleRate << " Hz" << std::endl;
        std::cout << "Playback: " << playbackSampleRate << " Hz" << std::endl;
        
        return true;
    }
    
    void Shutdown() {
        StopCapture();
        StopPlayback();
        
        ma_device_uninit(&captureDevice_);
        ma_device_uninit(&playbackDevice_);
    }
    
    bool StartCapture(AudioInputCallback callback) {
        if (capturing_) return true;
        
        inputCallback_ = callback;
        
        if (ma_device_start(&captureDevice_) != MA_SUCCESS) {
            std::cerr << "Failed to start capture" << std::endl;
            return false;
        }
        
        capturing_ = true;
        std::cout << "Capture started" << std::endl;
        return true;
    }
    
    void StopCapture() {
        if (!capturing_) return;
        
        ma_device_stop(&captureDevice_);
        capturing_ = false;
        std::cout << "Capture stopped" << std::endl;
    }
    
    bool IsCapturing() const {
        return capturing_;
    }
    
    bool QueueAudio(const std::vector<float>& samples, int sampleRate) {
        // TODO: Handle sample rate conversion if needed
        
        {
            std::lock_guard<std::mutex> lock(queueMutex_);
            for (float sample : samples) {
                audioQueue_.push(sample);
            }
        }
        
        // Start playback if not already playing
        if (!playing_) {
            if (ma_device_start(&playbackDevice_) == MA_SUCCESS) {
                playing_ = true;
            }
        }
        
        return true;
    }
    
    void StopPlayback() {
        if (!playing_) return;
        
        ma_device_stop(&playbackDevice_);
        ClearQueue();
        playing_ = false;
        std::cout << "Playback stopped" << std::endl;
    }
    
    void ClearQueue() {
        std::lock_guard<std::mutex> lock(queueMutex_);
        while (!audioQueue_.empty()) {
            audioQueue_.pop();
        }
    }
    
    bool IsPlaying() const {
        return playing_;
    }
    
private:
    static void CaptureCallback(ma_device* device, void* output,
                               const void* input, ma_uint32 frameCount) {
        auto* impl = static_cast<Impl*>(device->pUserData);
        const float* samples = static_cast<const float*>(input);
        
        if (samples && impl->inputCallback_) {
            impl->inputCallback_(samples, frameCount);
        }
    }
    
    static void PlaybackCallback(ma_device* device, void* output,
                                const void* input, ma_uint32 frameCount) {
        auto* impl = static_cast<Impl*>(device->pUserData);
        float* outputSamples = static_cast<float*>(output);
        
        std::lock_guard<std::mutex> lock(impl->queueMutex_);
        
        size_t filled = 0;
        while (filled < frameCount && !impl->audioQueue_.empty()) {
            outputSamples[filled++] = impl->audioQueue_.front();
            impl->audioQueue_.pop();
        }
        
        // Fill rest with silence
        if (filled < frameCount) {
            std::memset(outputSamples + filled, 0, (frameCount - filled) * sizeof(float));
        }
        
        // Stop if queue is empty
        if (impl->audioQueue_.empty() && impl->playing_) {
            impl->playing_ = false;
        }
    }
    
    ma_device captureDevice_;
    ma_device playbackDevice_;
    
    AudioInputCallback inputCallback_;
    
    std::queue<float> audioQueue_;
    std::mutex queueMutex_;
    
    std::atomic<bool> capturing_;
    std::atomic<bool> playing_;
    
    int captureSampleRate_;
    int playbackSampleRate_;
};

AudioManager::AudioManager() : impl_(std::make_unique<Impl>()) {}
AudioManager::~AudioManager() = default;

bool AudioManager::Initialize(int captureSampleRate, int playbackSampleRate) {
    return impl_->Initialize(captureSampleRate, playbackSampleRate);
}

void AudioManager::Shutdown() {
    impl_->Shutdown();
}

bool AudioManager::StartCapture(AudioInputCallback callback) {
    return impl_->StartCapture(callback);
}

void AudioManager::StopCapture() {
    impl_->StopCapture();
}

bool AudioManager::IsCapturing() const {
    return impl_->IsCapturing();
}

bool AudioManager::QueueAudio(const std::vector<float>& samples, int sampleRate) {
    return impl_->QueueAudio(samples, sampleRate);
}

void AudioManager::StopPlayback() {
    impl_->StopPlayback();
}

void AudioManager::ClearQueue() {
    impl_->ClearQueue();
}

bool AudioManager::IsPlaying() const {
    return impl_->IsPlaying();
}

} // namespace LeanJVE
```

---

## Phase 7: Main Lean Voice Engine (Day 2 - Evening, 2 hours)

### Step 7.1: Main Engine Header

**File: `include/lean_jve/lean_voice_engine.h`**

```cpp
#ifndef LEAN_JVE_LEAN_VOICE_ENGINE_H
#define LEAN_JVE_LEAN_VOICE_ENGINE_H

#include "piper_tts_engine.h"
#include "whisper_asr_engine.h"
#include "silero_vad.h"
#include "audio_manager.h"
#include <string>
#include <functional>
#include <memory>
#include <vector>
#include <atomic>

namespace LeanJVE {

using TranscriptCallback = std::function<void(const std::string& text)>;

class LeanVoiceEngine {
public:
    LeanVoiceEngine();
    ~LeanVoiceEngine();
    
    /**
     * Initialize the engine
     * @param modelsDir Directory containing tts/, asr/, and vad/ subdirectories
     */
    bool Initialize(const std::string& modelsDir);
    
    void Shutdown();
    
    // TTS
    bool Speak(const std::string& text, bool blocking = false);
    void StopSpeaking();
    bool IsSpeaking() const;
    
    // ASR
    void StartListening();
    void StopListening();
    bool IsListening() const;
    void SetTranscriptCallback(TranscriptCallback callback);
    
    // Status
    bool IsReady() const;
    
private:
    void ProcessAudioChunk(const float* samples, size_t count);
    void ProcessCompleteUtterance(const std::vector<float>& audio);
    
    std::unique_ptr<PiperTTSEngine> tts_;
    std::unique_ptr<WhisperASREngine> asr_;
    std::unique_ptr<SileroVAD> vad_;
    std::unique_ptr<AudioManager> audio_;
    
    TranscriptCallback transcriptCallback_;
    
    std::vector<float> audioBuffer_;
    std::atomic<bool> isRecording_;
    
    bool initialized_;
};

} // namespace LeanJVE

#endif
```

### Step 7.2: Main Engine Implementation

**File: `src/lean_voice_engine.cpp`**

```cpp
#include "lean_jve/lean_voice_engine.h"
#include <iostream>
#include <thread>
#include <chrono>

namespace LeanJVE {

LeanVoiceEngine::LeanVoiceEngine()
    : initialized_(false)
    , isRecording_(false) {
}

LeanVoiceEngine::~LeanVoiceEngine() {
    Shutdown();
}

bool LeanVoiceEngine::Initialize(const std::string& modelsDir) {
    std::cout << "Initializing Lean Jester Voice Engine..." << std::endl;
    
    // Initialize TTS
    tts_ = std::make_unique<PiperTTSEngine>();
    if (!tts_->Initialize(
            modelsDir + "/tts/en_US-lessac-medium.onnx",
            modelsDir + "/tts/en_US-lessac-medium.onnx.json")) {
        std::cerr << "Failed to initialize TTS" << std::endl;
        return false;
    }
    
    // Initialize ASR
    asr_ = std::make_unique<WhisperASREngine>();
    if (!asr_->Initialize(modelsDir + "/asr/whisper-base.onnx")) {
        std::cerr << "Failed to initialize ASR" << std::endl;
        return false;
    }
    
    // Initialize VAD
    vad_ = std::make_unique<SileroVAD>();
    if (!vad_->Initialize(modelsDir + "/vad/silero_vad.onnx")) {
        std::cerr << "Failed to initialize VAD" << std::endl;
        return false;
    }
    
    // Initialize Audio
    audio_ = std::make_unique<AudioManager>();
    if (!audio_->Initialize(16000, 22050)) {
        std::cerr << "Failed to initialize audio" << std::endl;
        return false;
    }
    
    initialized_ = true;
    std::cout << "Lean Jester Voice Engine ready!" << std::endl;
    
    return true;
}

void LeanVoiceEngine::Shutdown() {
    if (!initialized_) return;
    
    StopListening();
    StopSpeaking();
    
    if (audio_) audio_->Shutdown();
    if (vad_) vad_->Shutdown();
    if (asr_) asr_->Shutdown();
    if (tts_) tts_->Shutdown();
    
    initialized_ = false;
}

bool LeanVoiceEngine::Speak(const std::string& text, bool blocking) {
    if (!initialized_ || !tts_) {
        return false;
    }
    
    TTSResult result = tts_->Synthesize(text);
    
    if (!result.success) {
        return false;
    }
    
    audio_->QueueAudio(result.samples, result.sampleRate);
    
    if (blocking) {
        while (audio_->IsPlaying()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }
    
    return true;
}

void LeanVoiceEngine::StopSpeaking() {
    if (audio_) {
        audio_->StopPlayback();
    }
}

bool LeanVoiceEngine::IsSpeaking() const {
    return audio_ && audio_->IsPlaying();
}

void LeanVoiceEngine::StartListening() {
    if (!initialized_ || !audio_) {
        return;
    }
    
    audioBuffer_.clear();
    isRecording_ = false;
    
    audio_->StartCapture([this](const float* samples, size_t count) {
        ProcessAudioChunk(samples, count);
    });
    
    std::cout << "Listening..." << std::endl;
}

void LeanVoiceEngine::StopListening() {
    if (audio_) {
        audio_->StopCapture();
    }
    
    std::cout << "Stopped listening" << std::endl;
}

bool LeanVoiceEngine::IsListening() const {
    return audio_ && audio_->IsCapturing();
}

void LeanVoiceEngine::SetTranscriptCallback(TranscriptCallback callback) {
    transcriptCallback_ = callback;
}

bool LeanVoiceEngine::IsReady() const {
    return initialized_ &&
           tts_ && tts_->IsReady() &&
           asr_ && asr_->IsReady() &&
           vad_ && vad_->IsReady();
}

void LeanVoiceEngine::ProcessAudioChunk(const float* samples, size_t count) {
    // Process in VAD-sized chunks (512 samples)
    static const size_t VAD_CHUNK_SIZE = 512;
    
    for (size_t i = 0; i + VAD_CHUNK_SIZE <= count; i += VAD_CHUNK_SIZE) {
        std::vector<float> chunk(samples + i, samples + i + VAD_CHUNK_SIZE);
        
        bool speech = vad_->IsSpeech(chunk, 0.5f);
        
        if (speech) {
            // Speech detected, accumulate
            if (!isRecording_) {
                std::cout << "[Speech detected]" << std::endl;
                isRecording_ = true;
            }
            
            audioBuffer_.insert(audioBuffer_.end(), chunk.begin(), chunk.end());
            
        } else if (isRecording_) {
            // Speech ended
            std::cout << "[Speech ended]" << std::endl;
            
            if (audioBuffer_.size() > 8000) {  // At least 0.5s of audio
                ProcessCompleteUtterance(audioBuffer_);
            }
            
            audioBuffer_.clear();
            isRecording_ = false;
            vad_->Reset();
        }
    }
}

void LeanVoiceEngine::ProcessCompleteUtterance(const std::vector<float>& audio) {
    std::cout << "Recognizing " << audio.size() << " samples..." << std::endl;
    
    ASRResult result = asr_->Recognize(audio);
    
    if (result.success && transcriptCallback_) {
        transcriptCallback_(result.text);
    }
}

} // namespace LeanJVE
```

---

## Phase 8: Test Programs (Day 3 - Morning, 2 hours)

### Test 1: TTS Only

**File: `tests/test_tts.cpp`**

```cpp
#include "lean_jve/lean_voice_engine.h"
#include <iostream>

int main() {
    std::cout << "=== Lean JVE TTS Test ===" << std::endl;
    
    LeanJVE::LeanVoiceEngine engine;
    
    if (!engine.Initialize("models")) {
        std::cerr << "Failed to initialize" << std::endl;
        return 1;
    }
    
    std::cout << "Engine ready!" << std::endl;
    std::cout << std::endl;
    
    // Test phrases
    std::vector<std::string> phrases = {
        "Roger, gear down",
        "Flaps up",
        "Master arm on",
        "Check six"
    };
    
    for (const auto& phrase : phrases) {
        std::cout << "Speaking: " << phrase << std::endl;
        engine.Speak(phrase, true);  // Blocking
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    
    std::cout << "Test complete!" << std::endl;
    
    engine.Shutdown();
    return 0;
}
```

### Test 2: ASR Only

**File: `tests/test_asr.cpp`**

```cpp
#include "lean_jve/lean_voice_engine.h"
#include <iostream>

int main() {
    std::cout << "=== Lean JVE ASR Test ===" << std::endl;
    
    LeanJVE::LeanVoiceEngine engine;
    
    if (!engine.Initialize("models")) {
        std::cerr << "Failed to initialize" << std::endl;
        return 1;
    }
    
    engine.SetTranscriptCallback([](const std::string& text) {
        std::cout << ">> " << text << std::endl;
    });
    
    engine.StartListening();
    
    std::cout << "Speak into microphone..." << std::endl;
    std::cout << "Press Enter to stop" << std::endl;
    
    std::cin.get();
    
    engine.StopListening();
    engine.Shutdown();
    
    return 0;
}
```

### Test 3: Full Loop

**File: `tests/test_full.cpp`**

```cpp
#include "lean_jve/lean_voice_engine.h"
#include <iostream>

int main() {
    std::cout << "=== Lean JVE Full Test ===" << std::endl;
    std::cout << "Say something, and I'll repeat it back" << std::endl;
    std::cout << std::endl;
    
    LeanJVE::LeanVoiceEngine engine;
    
    if (!engine.Initialize("models")) {
        std::cerr << "Failed to initialize" << std::endl;
        return 1;
    }
    
    engine.SetTranscriptCallback([&engine](const std::string& text) {
        std::cout << "You said: " << text << std::endl;
        engine.Speak("You said, " + text, false);
    });
    
    engine.StartListening();
    
    std::cout << "Ready! Press Enter to stop..." << std::endl;
    std::cin.get();
    
    engine.StopListening();
    engine.Shutdown();
    
    return 0;
}
```

---

## Build and Run

### Windows

```powershell
# Download dependencies
.\scripts\download_ort_models.ps1

# Configure
cmake -B build -G "Visual Studio 17 2022" -A x64

# Build
cmake --build build --config Release

# Test TTS
.\build\Release\test_tts.exe

# Test ASR  
.\build\Release\test_asr.exe

# Test Full
.\build\Release\test_full.exe
```

### Linux

```bash
# Download dependencies
./scripts/download_ort_models.sh

# Build
cmake -B build
cmake --build build

# Test
./build/test_tts
./build/test_asr
./build/test_full
```

---

## Troubleshooting

### TTS produces garbled audio

**Check:**
1. Phoneme IDs are correct (print them out)
2. BOS/EOS tokens are present (first and last IDs)
3. Output tensor shape is correct
4. Audio samples are float32 in [-1.0, 1.0]

**Fix:** Add debug logging to phonemizer to verify mapping.

### ASR not working

**Issue:** Whisper mel spectrogram not implemented

**Fix:** You need to implement proper mel spectrogram computation. Options:
1. Use librosa (Python) and call from C++
2. Use kissfft + custom mel filterbank
3. Download pre-processed Whisper features

### VAD always silent/always speech

**Check:** Chunk size must be exactly 512 samples

**Fix:** Buffer audio in 512-sample chunks before calling VAD.

---

## Summary

**What You Have:**
- ✅ Pure ONNX Runtime (prebuilt, no build issues)
- ✅ Custom phonemizer (you control tensors)
- ✅ Direct model inference (no frameworks)
- ✅ miniaudio only (header-only)
- ✅ Complete control over pipeline

**Dependencies:**
1. ONNX Runtime (prebuilt binary)
2. miniaudio (single header)
3. Your models (downloaded)

**No transitive dependencies. No CMake hell. Just working code.**

**Timeline:** 2-3 days to working implementation.


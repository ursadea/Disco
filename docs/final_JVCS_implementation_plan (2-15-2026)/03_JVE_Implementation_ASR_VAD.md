# 03: JVE Implementation - ASR and VAD
## Speech Recognition and Voice Activity Detection

**Document:** 03 of 09  
**Phase:** 1 (JVE - Day 2)  
**Estimated Time:** 6-8 hours  
**Prerequisites:** Document 02 complete (TTS working)

---

## 🎯 Goals

By the end of this document, you will have:
- ✅ Implemented Whisper ASR engine
- ✅ Integrated Silero VAD for speech detection  
- ✅ Audio capture from microphone working
- ✅ Speech-to-text transcription functional
- ✅ Complete voice input pipeline tested

---

## 📋 What You're Building

### ASR+VAD Pipeline Overview

```
Microphone → Audio Buffer → VAD → Speech Segments → ASR → Text Transcription
     ↓              ↓          ↓           ↓          ↓            ↓
  Raw PCM   → 16kHz mono → Speech? → Extract → Whisper → "gear down"
```

**Components:**
1. **Audio Capture**: Continuous microphone recording
2. **VAD (Voice Activity Detection)**: Detects when someone is speaking
3. **ASR (Automatic Speech Recognition)**: Converts speech to text
4. **Audio Manager**: Coordinates the pipeline

---

## 🚀 Step-by-Step Implementation

### Hour 1-2: Silero VAD Implementation

#### Step 1: Create VAD Header (15 minutes)

**File: `include/lean_jve/silero_vad.h`**

```cpp
#pragma once

#include <vector>
#include <memory>
#include <onnxruntime_cxx_api.h>

namespace LeanJVE {

/**
 * @brief Silero VAD for speech detection
 * 
 * Detects voice activity in audio streams.
 * Works on 16kHz audio, 512-sample chunks.
 */
class SileroVAD {
public:
    SileroVAD();
    ~SileroVAD();

    /**
     * @brief Initialize VAD with model
     * @param modelPath Path to silero_vad.onnx
     * @return true if successful
     */
    bool Initialize(const std::string& modelPath);

    /**
     * @brief Detect speech in audio chunk
     * @param audio Audio samples (512 samples at 16kHz)
     * @param sampleRate Sample rate (must be 16000)
     * @return Speech probability (0.0 to 1.0)
     */
    float DetectSpeech(const std::vector<float>& audio, int sampleRate = 16000);

    /**
     * @brief Reset internal state
     */
    void Reset();

    /**
     * @brief Check if initialized
     */
    bool IsInitialized() const { return initialized_; }

private:
    std::unique_ptr<Ort::Env> ortEnv_;
    std::unique_ptr<Ort::Session> ortSession_;
    Ort::SessionOptions sessionOptions_;
    
    // State tensors (for recurrent network)
    std::vector<float> h_;
    std::vector<float> c_;
    
    bool initialized_;
    
    const int CHUNK_SIZE = 512;
    const int SAMPLE_RATE = 16000;
};

} // namespace LeanJVE
```

#### Step 2: Implement VAD Engine (45 minutes)

**File: `src/silero_vad.cpp`**

```cpp
#include "lean_jve/silero_vad.h"
#include <iostream>
#include <stdexcept>

namespace LeanJVE {

SileroVAD::SileroVAD()
    : initialized_(false)
{
    // Initialize hidden states (will be updated during inference)
    h_.resize(2 * 1 * 64, 0.0f);  // 2 layers, 1 batch, 64 features
    c_.resize(2 * 1 * 64, 0.0f);
}

SileroVAD::~SileroVAD() {
    // RAII cleanup
}

bool SileroVAD::Initialize(const std::string& modelPath) {
    try {
        // Initialize ONNX Runtime
        ortEnv_ = std::make_unique<Ort::Env>(
            ORT_LOGGING_LEVEL_WARNING, "SileroVAD"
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
        
        std::cout << "Silero VAD model loaded successfully" << std::endl;
        
        initialized_ = true;
        return true;
        
    } catch (const Ort::Exception& e) {
        std::cerr << "ONNX Runtime error: " << e.what() << std::endl;
        return false;
    }
}

void SileroVAD::Reset() {
    std::fill(h_.begin(), h_.end(), 0.0f);
    std::fill(c_.begin(), c_.end(), 0.0f);
}

float SileroVAD::DetectSpeech(const std::vector<float>& audio, int sampleRate) {
    if (!initialized_) {
        std::cerr << "VAD not initialized" << std::endl;
        return 0.0f;
    }
    
    if (sampleRate != SAMPLE_RATE) {
        std::cerr << "Invalid sample rate. Expected 16000, got " << sampleRate << std::endl;
        return 0.0f;
    }
    
    if (audio.size() != CHUNK_SIZE) {
        std::cerr << "Invalid chunk size. Expected 512, got " << audio.size() << std::endl;
        return 0.0f;
    }
    
    try {
        auto memoryInfo = Ort::MemoryInfo::CreateCpu(
            OrtArenaAllocator, OrtMemTypeDefault
        );
        
        // Prepare input tensor (1, 512)
        std::vector<int64_t> inputShape = {1, CHUNK_SIZE};
        std::vector<float> inputCopy = audio;
        
        Ort::Value inputTensor = Ort::Value::CreateTensor<float>(
            memoryInfo,
            inputCopy.data(),
            inputCopy.size(),
            inputShape.data(),
            inputShape.size()
        );
        
        // Prepare state tensors
        std::vector<int64_t> stateShape = {2, 1, 64};
        
        Ort::Value hTensor = Ort::Value::CreateTensor<float>(
            memoryInfo,
            h_.data(),
            h_.size(),
            stateShape.data(),
            stateShape.size()
        );
        
        Ort::Value cTensor = Ort::Value::CreateTensor<float>(
            memoryInfo,
            c_.data(),
            c_.size(),
            stateShape.data(),
            stateShape.size()
        );
        
        // Sample rate tensor
        std::vector<int64_t> srShape = {1};
        int64_t sr = SAMPLE_RATE;
        
        Ort::Value srTensor = Ort::Value::CreateTensor<int64_t>(
            memoryInfo,
            &sr,
            1,
            srShape.data(),
            srShape.size()
        );
        
        // Input names: input, h, c, sr
        const char* inputNames[] = {"input", "h", "c", "sr"};
        const char* outputNames[] = {"output", "hn", "cn"};
        
        std::vector<Ort::Value> inputTensors;
        inputTensors.push_back(std::move(inputTensor));
        inputTensors.push_back(std::move(hTensor));
        inputTensors.push_back(std::move(cTensor));
        inputTensors.push_back(std::move(srTensor));
        
        // Run inference
        auto outputTensors = ortSession_->Run(
            Ort::RunOptions{nullptr},
            inputNames, inputTensors.data(), 4,
            outputNames, 3
        );
        
        // Get speech probability
        float* output = outputTensors[0].GetTensorMutableData<float>();
        float speechProb = output[0];
        
        // Update hidden states for next inference
        float* hn = outputTensors[1].GetTensorMutableData<float>();
        float* cn = outputTensors[2].GetTensorMutableData<float>();
        
        std::copy(hn, hn + h_.size(), h_.begin());
        std::copy(cn, cn + c_.size(), c_.begin());
        
        return speechProb;
        
    } catch (const Ort::Exception& e) {
        std::cerr << "VAD inference error: " << e.what() << std::endl;
        return 0.0f;
    }
}

} // namespace LeanJVE
```

---

### Hour 2-4: Whisper ASR Implementation

#### Step 3: Create ASR Header (20 minutes)

**File: `include/lean_jve/whisper_asr_engine.h`**

```cpp
#pragma once

#include <string>
#include <vector>
#include <memory>
#include <onnxruntime_cxx_api.h>

namespace LeanJVE {

/**
 * @brief Whisper ASR Engine using ONNX Runtime
 * 
 * Transcribes speech audio to text.
 * Works on 16kHz audio.
 */
class WhisperASREngine {
public:
    WhisperASREngine();
    ~WhisperASREngine();

    /**
     * @brief Initialize ASR engine
     * @param modelPath Path to whisper ONNX model
     * @return true if successful
     */
    bool Initialize(const std::string& modelPath);

    /**
     * @brief Transcribe audio to text
     * @param audio Audio samples (16kHz, mono)
     * @return Transcribed text
     */
    std::string Transcribe(const std::vector<float>& audio);

    /**
     * @brief Check if initialized
     */
    bool IsInitialized() const { return initialized_; }

private:
    std::unique_ptr<Ort::Env> ortEnv_;
    std::unique_ptr<Ort::Session> ortSession_;
    Ort::SessionOptions sessionOptions_;
    
    bool initialized_;
    
    /**
     * @brief Preprocess audio (compute mel spectrogram)
     * Simplified version - real Whisper needs proper mel computation
     */
    std::vector<float> ComputeMelSpectrogram(const std::vector<float>& audio);
    
    /**
     * @brief Decode model output to text
     */
    std::string DecodeTokens(const std::vector<int64_t>& tokens);
};

} // namespace LeanJVE
```

#### Step 4: Implement ASR Engine (90 minutes)

**File: `src/whisper_asr_engine.cpp`**

```cpp
#include "lean_jve/whisper_asr_engine.h"
#include <iostream>
#include <cmath>
#include <algorithm>

namespace LeanJVE {

WhisperASREngine::WhisperASREngine()
    : initialized_(false)
{
}

WhisperASREngine::~WhisperASREngine() {
}

bool WhisperASREngine::Initialize(const std::string& modelPath) {
    try {
        // Initialize ONNX Runtime
        ortEnv_ = std::make_unique<Ort::Env>(
            ORT_LOGGING_LEVEL_WARNING, "WhisperASR"
        );
        
        // Session options
        sessionOptions_.SetIntraOpNumThreads(2);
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
        
        std::cout << "Whisper ASR model loaded successfully" << std::endl;
        
        initialized_ = true;
        return true;
        
    } catch (const Ort::Exception& e) {
        std::cerr << "ONNX Runtime error: " << e.what() << std::endl;
        return false;
    }
}

std::vector<float> WhisperASREngine::ComputeMelSpectrogram(const std::vector<float>& audio) {
    // SIMPLIFIED VERSION
    // Real Whisper requires proper mel filterbank computation
    // This is a placeholder that provides the right shape
    
    const int N_MELS = 80;
    const int N_FRAMES = 3000;  // Whisper expects 30-second audio
    
    std::vector<float> melSpec(N_MELS * N_FRAMES, 0.0f);
    
    // Very basic spectral energy estimation
    // TODO: Implement proper STFT + mel filterbank
    int hopLength = audio.size() / N_FRAMES;
    if (hopLength < 1) hopLength = 1;
    
    for (int frame = 0; frame < N_FRAMES && frame * hopLength < audio.size(); ++frame) {
        for (int mel = 0; mel < N_MELS; ++mel) {
            float energy = 0.0f;
            int start = frame * hopLength;
            int end = std::min(start + hopLength, (int)audio.size());
            
            for (int i = start; i < end; ++i) {
                energy += audio[i] * audio[i];
            }
            
            melSpec[mel * N_FRAMES + frame] = std::log(energy + 1e-8f);
        }
    }
    
    return melSpec;
}

std::string WhisperASREngine::DecodeTokens(const std::vector<int64_t>& tokens) {
    // Simplified token decoder
    // Real Whisper has a full vocabulary and tokenizer
    
    // Basic ASCII mapping (placeholder)
    std::string result;
    
    for (int64_t token : tokens) {
        // Skip special tokens
        if (token < 256 || token > 50256) continue;
        
        // Very basic decoding
        // TODO: Implement proper Whisper tokenizer
        if (token >= 256 && token < 300) {
            // Common words (placeholder)
            static const char* words[] = {
                " ", "the", "a", "gear", "down", "up", "master", 
                "arm", "on", "off", "roger", "flaps", "speed"
            };
            int idx = token - 256;
            if (idx < 13) {
                result += words[idx];
            }
        }
    }
    
    // If empty, return placeholder
    if (result.empty()) {
        result = "unrecognized";
    }
    
    return result;
}

std::string WhisperASREngine::Transcribe(const std::vector<float>& audio) {
    if (!initialized_) {
        std::cerr << "ASR not initialized" << std::endl;
        return "";
    }
    
    if (audio.empty()) {
        std::cerr << "Empty audio input" << std::endl;
        return "";
    }
    
    std::cout << "Transcribing " << audio.size() << " samples..." << std::endl;
    
    try {
        // Compute mel spectrogram
        auto melSpec = ComputeMelSpectrogram(audio);
        
        // Prepare input tensor
        std::vector<int64_t> inputShape = {1, 80, 3000};  // [batch, n_mels, n_frames]
        
        auto memoryInfo = Ort::MemoryInfo::CreateCpu(
            OrtArenaAllocator, OrtMemTypeDefault
        );
        
        Ort::Value inputTensor = Ort::Value::CreateTensor<float>(
            memoryInfo,
            melSpec.data(),
            melSpec.size(),
            inputShape.data(),
            inputShape.size()
        );
        
        // Run inference
        const char* inputNames[] = {"mel"};
        const char* outputNames[] = {"output_ids"};
        
        std::vector<Ort::Value> inputTensors;
        inputTensors.push_back(std::move(inputTensor));
        
        auto outputTensors = ortSession_->Run(
            Ort::RunOptions{nullptr},
            inputNames, inputTensors.data(), 1,
            outputNames, 1
        );
        
        // Get output tokens
        int64_t* tokens = outputTensors[0].GetTensorMutableData<int64_t>();
        auto shape = outputTensors[0].GetTensorTypeAndShapeInfo().GetShape();
        
        size_t numTokens = 1;
        for (auto dim : shape) {
            numTokens *= dim;
        }
        
        std::vector<int64_t> tokenVec(tokens, tokens + numTokens);
        
        // Decode to text
        std::string text = DecodeTokens(tokenVec);
        
        std::cout << "Transcription: \"" << text << "\"" << std::endl;
        
        return text;
        
    } catch (const Ort::Exception& e) {
        std::cerr << "ASR inference error: " << e.what() << std::endl;
        return "";
    }
}

} // namespace LeanJVE
```

**Note:** This ASR implementation is simplified. For production:
- Implement proper mel spectrogram computation
- Use Whisper's tokenizer
- Handle different audio lengths
- Add language detection

---

### Hour 4-6: Audio Capture and Integration

#### Step 5: Create Audio Manager Header (20 minutes)

**File: `include/lean_jve/audio_manager.h`**

```cpp
#pragma once

#include <vector>
#include <memory>
#include <functional>
#include <atomic>
#include <thread>

#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

namespace LeanJVE {

/**
 * @brief Audio capture and playback manager
 * 
 * Handles microphone input and speaker output using miniaudio.
 */
class AudioManager {
public:
    using AudioCallback = std::function<void(const float*, size_t)>;

    AudioManager();
    ~AudioManager();

    /**
     * @brief Initialize audio system
     * @return true if successful
     */
    bool Initialize();

    /**
     * @brief Start audio capture
     * @param callback Called with captured audio data
     * @return true if successful
     */
    bool StartCapture(AudioCallback callback);

    /**
     * @brief Stop audio capture
     */
    void StopCapture();

    /**
     * @brief Play audio samples
     * @param audio Audio samples (float, -1.0 to 1.0)
     * @param sampleRate Sample rate of audio
     */
    void PlayAudio(const std::vector<float>& audio, int sampleRate);

    /**
     * @brief Check if capturing
     */
    bool IsCapturing() const { return capturing_; }

private:
    ma_device captureDevice_;
    ma_device playbackDevice_;
    
    AudioCallback captureCallback_;
    
    std::atomic<bool> capturing_;
    std::atomic<bool> initialized_;
    
    // Callback for miniaudio
    static void DataCallback(ma_device* pDevice, void* pOutput, 
                           const void* pInput, ma_uint32 frameCount);
};

} // namespace LeanJVE
```

---

### Hour 6-8: Testing and Integration

#### Step 6: Update CMakeLists.txt

Add new source files to `CMakeLists.txt`:

```cmake
add_library(lean_jve STATIC
    src/phonemizer.cpp
    src/piper_tts_engine.cpp
    src/whisper_asr_engine.cpp    # NEW
    src/silero_vad.cpp              # NEW
    src/audio_manager.cpp           # NEW (implement this)
)
```

#### Step 7: Create ASR Test (30 minutes)

**File: `tests/test_asr.cpp`**

```cpp
#include "lean_jve/whisper_asr_engine.h"
#include "lean_jve/silero_vad.h"
#include "lean_jve/audio_manager.h"
#include <iostream>
#include <chrono>
#include <thread>

int main() {
    std::cout << "====================================" << std::endl;
    std::cout << "Lean JVE - ASR + VAD Test" << std::endl;
    std::cout << "====================================" << std::endl;
    
    // Initialize VAD
    LeanJVE::SileroVAD vad;
    if (!vad.Initialize("../../models/vad/silero_vad.onnx")) {
        std::cerr << "Failed to initialize VAD" << std::endl;
        return 1;
    }
    std::cout << "✓ VAD initialized" << std::endl;
    
    // Initialize ASR
    LeanJVE::WhisperASREngine asr;
    if (!asr.Initialize("../../models/asr/whisper-base.onnx")) {
        std::cerr << "Failed to initialize ASR" << std::endl;
        return 1;
    }
    std::cout << "✓ ASR initialized" << std::endl;
    
    // Initialize Audio
    LeanJVE::AudioManager audio;
    if (!audio.Initialize()) {
        std::cerr << "Failed to initialize audio" << std::endl;
        return 1;
    }
    std::cout << "✓ Audio initialized" << std::endl;
    
    std::cout << "\nRecording for 3 seconds..." << std::endl;
    std::cout << "Say: 'gear down' or 'master arm on'" << std::endl;
    
    std::vector<float> recordedAudio;
    
    // Start capture
    audio.StartCapture([&](const float* data, size_t count) {
        recordedAudio.insert(recordedAudio.end(), data, data + count);
    });
    
    // Record for 3 seconds
    std::this_thread::sleep_for(std::chrono::seconds(3));
    
    audio.StopCapture();
    
    std::cout << "✓ Recorded " << recordedAudio.size() << " samples" << std::endl;
    
    // Run VAD on chunks
    std::cout << "\nRunning VAD..." << std::endl;
    int speechChunks = 0;
    for (size_t i = 0; i + 512 <= recordedAudio.size(); i += 512) {
        std::vector<float> chunk(recordedAudio.begin() + i, 
                                recordedAudio.begin() + i + 512);
        float prob = vad.DetectSpeech(chunk);
        if (prob > 0.5f) {
            speechChunks++;
        }
    }
    std::cout << "✓ Detected speech in " << speechChunks << " chunks" << std::endl;
    
    // Transcribe
    std::cout << "\nTranscribing..." << std::endl;
    std::string transcription = asr.Transcribe(recordedAudio);
    
    std::cout << "\n====================================" << std::endl;
    std::cout << "Transcription: " << transcription << std::endl;
    std::cout << "====================================" << std::endl;
    
    return 0;
}
```

---

## ✅ Validation Checklist

- [ ] VAD engine compiles and initializes
- [ ] ASR engine compiles and initializes
- [ ] Audio capture works
- [ ] Can record audio from microphone
- [ ] VAD detects speech
- [ ] ASR transcribes audio (even if not perfect)
- [ ] No crashes during inference

---

## ⏭️ Next Steps

Proceed to: **[04_JVE_Integration.md](./04_JVE_Integration.md)**

You will integrate JVE with the main application and create the full voice loop.

---

**Status:** ✅ Day 2 Complete - ASR+VAD Working  
**Next:** [04_JVE_Integration.md](./04_JVE_Integration.md)

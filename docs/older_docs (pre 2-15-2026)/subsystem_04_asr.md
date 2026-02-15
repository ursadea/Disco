# Subsystem 04: ASR (Automatic Speech Recognition)

## Overview

The ASR subsystem converts audio to text using offline models. It's designed to be engine-agnostic with a clean interface, initially implementing Whisper via ONNX Runtime for high-quality, local speech recognition.

## Responsibilities

1. Load and initialize ASR models
2. Process audio buffers to generate text transcriptions
3. Provide confidence scores for recognition quality
4. Support multiple languages (initially English)
5. Handle activation (PTT or continuous listening)
6. Optimize for low latency

## Key Components

### 1. ASR Engine Interface

**Purpose:** Abstract different ASR implementations

**Interface:**
```cpp
struct ASRResult {
    std::string text;
    float confidence;  // 0.0 - 1.0
    std::chrono::milliseconds processing_time;
    std::vector<std::pair<std::string, float>> alternatives;  // Alternative transcriptions with confidence
    
    bool IsValid() const { return confidence > 0.0f && !text.empty(); }
};

class IASREngine {
public:
    virtual ~IASREngine() = default;
    
    virtual bool Initialize(const std::string& model_path) = 0;
    virtual void Shutdown() = 0;
    
    virtual ASRResult Recognize(const float* audio_samples, size_t sample_count) = 0;
    virtual ASRResult RecognizeAsync(const float* audio_samples, size_t sample_count) = 0;
    
    virtual bool IsReady() const = 0;
    virtual std::string GetEngineName() const = 0;
    virtual std::string GetModelInfo() const = 0;
    
    // Language support
    virtual bool SetLanguage(const std::string& language_code) = 0;
    virtual std::vector<std::string> GetSupportedLanguages() const = 0;
};
```

### 2. Whisper ONNX Engine Implementation

**Purpose:** Concrete implementation using Whisper models

**Interface:**
```cpp
class WhisperONNXEngine : public IASREngine {
public:
    WhisperONNXEngine();
    ~WhisperONNXEngine() override;
    
    bool Initialize(const std::string& model_path) override;
    void Shutdown() override;
    
    ASRResult Recognize(const float* audio_samples, size_t sample_count) override;
    ASRResult RecognizeAsync(const float* audio_samples, size_t sample_count) override;
    
    bool IsReady() const override { return session_ != nullptr; }
    std::string GetEngineName() const override { return "Whisper-ONNX"; }
    std::string GetModelInfo() const override;
    
    bool SetLanguage(const std::string& language_code) override;
    std::vector<std::string> GetSupportedLanguages() const override;
    
    // Whisper-specific options
    void SetBeamSize(int beam_size);
    void SetTemperature(float temperature);
    void EnableVADFilter(bool enable);
    
private:
    std::vector<float> PreprocessAudio(const float* samples, size_t count);
    std::vector<int64_t> RunEncoder(const std::vector<float>& mel_spectrogram);
    std::string RunDecoder(const std::vector<int64_t>& encoder_output);
    float CalculateConfidence(const std::vector<float>& logits);
    
    std::unique_ptr<Ort::Env> onnx_env_;
    std::unique_ptr<Ort::Session> session_;
    std::unique_ptr<Ort::SessionOptions> session_options_;
    
    std::string model_path_;
    std::string language_code_;
    
    int beam_size_;
    float temperature_;
    bool vad_enabled_;
    
    // Threading for async
    std::unique_ptr<std::thread> worker_thread_;
    std::queue<std::future<ASRResult>> pending_results_;
    std::mutex queue_mutex_;
};
```

**Initialization:**
```cpp
bool WhisperONNXEngine::Initialize(const std::string& model_path) {
    LOG_INFO("Initializing Whisper-ONNX engine with model: " + model_path);
    
    model_path_ = model_path;
    
    try {
        // Create ONNX Runtime environment
        onnx_env_ = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "WhisperASR");
        
        // Session options
        session_options_ = std::make_unique<Ort::SessionOptions>();
        session_options_->SetIntraOpNumThreads(4);
        session_options_->SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
        
        // Enable GPU if available
#ifdef USE_CUDA
        OrtCUDAProviderOptions cuda_options;
        cuda_options.device_id = 0;
        session_options_->AppendExecutionProvider_CUDA(cuda_options);
        LOG_INFO("CUDA execution provider enabled");
#endif
        
        // Load model
#ifdef _WIN32
        std::wstring wide_path = std::wstring(model_path.begin(), model_path.end());
        session_ = std::make_unique<Ort::Session>(*onnx_env_, wide_path.c_str(), *session_options_);
#else
        session_ = std::make_unique<Ort::Session>(*onnx_env_, model_path.c_str(), *session_options_);
#endif
        
        LOG_INFO("Whisper-ONNX engine initialized successfully");
        return true;
    }
    catch (const Ort::Exception& e) {
        LOG_ERROR("Failed to initialize Whisper-ONNX: " + std::string(e.what()));
        return false;
    }
}
```

**Recognition:**
```cpp
ASRResult WhisperONNXEngine::Recognize(const float* audio_samples, size_t sample_count) {
    auto start_time = std::chrono::steady_clock::now();
    
    ASRResult result;
    result.confidence = 0.0f;
    
    try {
        // 1. Preprocess audio (convert to mel spectrogram)
        std::vector<float> mel_features = PreprocessAudio(audio_samples, sample_count);
        
        // 2. Run encoder
        std::vector<int64_t> encoder_output = RunEncoder(mel_features);
        
        // 3. Run decoder
        std::string transcription = RunDecoder(encoder_output);
        
        // 4. Post-process
        result.text = PostProcessText(transcription);
        result.confidence = CalculateConfidence(encoder_output);
        
        auto end_time = std::chrono::steady_clock::now();
        result.processing_time = std::chrono::duration_cast<std::chrono::milliseconds>(
            end_time - start_time);
        
        LOG_DEBUG("ASR result: '" + result.text + "' (confidence: " + 
                 std::to_string(result.confidence) + ", time: " + 
                 std::to_string(result.processing_time.count()) + "ms)");
    }
    catch (const std::exception& e) {
        LOG_ERROR("ASR recognition failed: " + std::string(e.what()));
        result.confidence = 0.0f;
    }
    
    return result;
}
```

**Audio Preprocessing (Mel Spectrogram):**
```cpp
std::vector<float> WhisperONNXEngine::PreprocessAudio(const float* samples, size_t count) {
    // Whisper expects 30 seconds of audio at 16kHz = 480,000 samples
    // Pad or trim to this length
    const size_t EXPECTED_SAMPLES = 480000;
    std::vector<float> padded_audio(EXPECTED_SAMPLES, 0.0f);
    
    size_t copy_count = std::min(count, EXPECTED_SAMPLES);
    std::copy(samples, samples + copy_count, padded_audio.begin());
    
    // Compute mel spectrogram
    // Whisper uses 80 mel bins, 25ms window, 10ms hop
    const int n_mels = 80;
    const int n_fft = 400;  // 25ms at 16kHz
    const int hop_length = 160;  // 10ms at 16kHz
    
    std::vector<float> mel_features = ComputeMelSpectrogram(
        padded_audio.data(), 
        EXPECTED_SAMPLES,
        n_fft,
        hop_length,
        n_mels
    );
    
    return mel_features;
}

std::vector<float> ComputeMelSpectrogram(const float* audio, size_t length,
                                         int n_fft, int hop_length, int n_mels) {
    // This is complex - in practice, use a library like:
    // - KissFFT for FFT
    // - Custom mel filter bank implementation
    // OR use a pre-computed feature extractor from Whisper.cpp
    
    // Simplified placeholder:
    std::vector<float> mel_features;
    
    // Compute STFT
    int n_frames = (length - n_fft) / hop_length + 1;
    
    for (int frame = 0; frame < n_frames; ++frame) {
        int start = frame * hop_length;
        
        // Apply window, compute FFT, convert to mel scale
        // ... (implementation details)
        
        for (int mel = 0; mel < n_mels; ++mel) {
            mel_features.push_back(/* mel value */);
        }
    }
    
    return mel_features;
}
```

**Alternative: Use Whisper.cpp**

For easier integration, consider using the Whisper.cpp library which handles preprocessing:

```cpp
#include "whisper.h"

class WhisperCppEngine : public IASREngine {
public:
    bool Initialize(const std::string& model_path) override {
        whisper_ctx_ = whisper_init_from_file(model_path.c_str());
        return whisper_ctx_ != nullptr;
    }
    
    ASRResult Recognize(const float* audio_samples, size_t sample_count) override {
        ASRResult result;
        
        whisper_full_params params = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
        params.language = "en";
        params.translate = false;
        params.print_progress = false;
        
        int ret = whisper_full(whisper_ctx_, params, audio_samples, sample_count);
        
        if (ret == 0) {
            int n_segments = whisper_full_n_segments(whisper_ctx_);
            for (int i = 0; i < n_segments; ++i) {
                const char* text = whisper_full_get_segment_text(whisper_ctx_, i);
                result.text += text;
            }
            
            result.confidence = 0.95f;  // Whisper.cpp doesn't provide confidence
        }
        
        return result;
    }
    
private:
    whisper_context* whisper_ctx_;
};
```

### 3. ASR Manager

**Purpose:** High-level orchestration of ASR processing

**Interface:**
```cpp
class ASRManager {
public:
    ASRManager(ConfigManager& config, EventBus& event_bus);
    ~ASRManager();
    
    bool Initialize();
    void Shutdown();
    
    // Process audio buffer
    void ProcessAudio(const float* samples, size_t sample_count);
    
    // Activation control
    void Activate();    // Start listening (PTT pressed or hotword detected)
    void Deactivate();  // Stop listening (PTT released or silence)
    
    bool IsActive() const;
    bool IsProcessing() const;
    
    // Engine management
    void SetEngine(std::unique_ptr<IASREngine> engine);
    IASREngine* GetEngine() const;
    
private:
    void OnASRComplete(const ASRResult& result);
    void ClearAudioBuffer();
    
    ConfigManager& config_;
    EventBus& event_bus_;
    
    std::unique_ptr<IASREngine> engine_;
    
    // Audio buffering
    std::vector<float> audio_buffer_;
    std::mutex buffer_mutex_;
    
    std::atomic<bool> is_active_;
    std::atomic<bool> is_processing_;
    
    // Threading
    std::unique_ptr<std::thread> processing_thread_;
    std::queue<std::vector<float>> processing_queue_;
    std::mutex queue_mutex_;
    std::condition_variable queue_cv_;
};
```

**Implementation:**
```cpp
bool ASRManager::Initialize() {
    LOG_INFO("Initializing ASR Manager...");
    
    // Determine engine type from config
    std::string engine_type = config_.Get<std::string>("asr.engine", "whisper");
    std::string model_path = config_.Get<std::string>("asr.model_path", "");
    
    if (model_path.empty()) {
        LOG_ERROR("ASR model path not configured");
        return false;
    }
    
    // Create engine
    if (engine_type == "whisper") {
        engine_ = std::make_unique<WhisperONNXEngine>();
    }
    // Add other engines here...
    else {
        LOG_ERROR("Unknown ASR engine type: " + engine_type);
        return false;
    }
    
    // Initialize engine
    if (!engine_->Initialize(model_path)) {
        LOG_ERROR("Failed to initialize ASR engine");
        return false;
    }
    
    // Start processing thread
    processing_thread_ = std::make_unique<std::thread>([this]() {
        ProcessingWorker();
    });
    
    LOG_INFO("ASR Manager initialized successfully");
    return true;
}

void ASRManager::ProcessAudio(const float* samples, size_t sample_count) {
    if (!is_active_) return;
    
    std::lock_guard<std::mutex> lock(buffer_mutex_);
    audio_buffer_.insert(audio_buffer_.end(), samples, samples + sample_count);
    
    // Check if we have enough audio (e.g., 3 seconds)
    const size_t MAX_BUFFER_SIZE = 48000;  // 3 seconds at 16kHz
    if (audio_buffer_.size() > MAX_BUFFER_SIZE) {
        LOG_WARNING("Audio buffer full, truncating");
        audio_buffer_.resize(MAX_BUFFER_SIZE);
    }
}

void ASRManager::Activate() {
    LOG_DEBUG("ASR activated");
    is_active_ = true;
    ClearAudioBuffer();
}

void ASRManager::Deactivate() {
    LOG_DEBUG("ASR deactivated");
    is_active_ = false;
    
    // Process accumulated audio
    std::vector<float> buffer_copy;
    {
        std::lock_guard<std::mutex> lock(buffer_mutex_);
        buffer_copy = audio_buffer_;
        audio_buffer_.clear();
    }
    
    if (!buffer_copy.empty()) {
        // Queue for processing
        {
            std::lock_guard<std::mutex> lock(queue_mutex_);
            processing_queue_.push(std::move(buffer_copy));
        }
        queue_cv_.notify_one();
    }
}

void ASRManager::ProcessingWorker() {
    while (true) {
        std::unique_lock<std::mutex> lock(queue_mutex_);
        queue_cv_.wait(lock, [this] { 
            return !processing_queue_.empty() || !running_; 
        });
        
        if (!running_ && processing_queue_.empty()) break;
        
        std::vector<float> audio = std::move(processing_queue_.front());
        processing_queue_.pop();
        lock.unlock();
        
        // Process
        is_processing_ = true;
        ASRResult result = engine_->Recognize(audio.data(), audio.size());
        is_processing_ = false;
        
        // Publish result
        OnASRComplete(result);
    }
}

void ASRManager::OnASRComplete(const ASRResult& result) {
    if (!result.IsValid()) {
        LOG_WARNING("ASR produced invalid result");
        return;
    }
    
    LOG_INFO("ASR transcription: '" + result.text + "' (confidence: " + 
             std::to_string(result.confidence) + ")");
    
    // Publish event
    Event evt;
    evt.type = EventType::ASR_RESULT;
    evt.data = std::make_any<ASRResult>(result);
    event_bus_.Publish(evt);
}
```

### 4. Model Selection and Optimization

**Whisper Model Variants:**

| Model | Size | Speed | Accuracy | Use Case |
|-------|------|-------|----------|----------|
| tiny | 39 MB | Very Fast | Lower | Quick testing |
| base | 74 MB | Fast | Good | Real-time use |
| small | 244 MB | Medium | Better | Balanced |
| medium | 769 MB | Slow | Great | High accuracy |
| large | 1.5 GB | Very Slow | Best | Offline processing |

**Recommendation:** Start with `base` for development, optionally upgrade to `small` for production.

**Quantization:**

Use INT8 quantization to reduce model size and increase speed:

```bash
# Convert Whisper PyTorch model to ONNX
python convert_whisper_to_onnx.py --model base --quantize int8

# Result: whisper-base-int8.onnx (much smaller and faster)
```

**GPU Acceleration:**

Enable CUDA or DirectML for faster inference:

```cpp
// CUDA
OrtCUDAProviderOptions cuda_options;
cuda_options.device_id = 0;
session_options_->AppendExecutionProvider_CUDA(cuda_options);

// DirectML (Windows)
session_options_->AppendExecutionProvider_DML(0);
```

### 5. Confidence Thresholding

Low-confidence results should be filtered or flagged:

```cpp
const float MIN_CONFIDENCE = 0.6f;

void ASRManager::OnASRComplete(const ASRResult& result) {
    if (result.confidence < MIN_CONFIDENCE) {
        LOG_WARNING("Low confidence ASR result: " + result.text + 
                   " (confidence: " + std::to_string(result.confidence) + ")");
        
        // Ask user to repeat
        Event evt;
        evt.type = EventType::ASR_LOW_CONFIDENCE;
        evt.data = std::make_any<ASRResult>(result);
        event_bus_.Publish(evt);
        return;
    }
    
    // Normal processing...
}
```

## Integration with Audio Subsystem

**Connection via Event Bus:**

```cpp
// In Application::Initialize()

// Subscribe ASR to PTT events
event_bus_.Subscribe(EventType::PTT_ACTIVATED, [this](const Event& e) {
    asr_manager_->Activate();
});

event_bus_.Subscribe(EventType::PTT_DEACTIVATED, [this](const Event& e) {
    asr_manager_->Deactivate();
});

// Feed audio to ASR
audio_manager_->StartCapture([this](const float* samples, size_t count) {
    asr_manager_->ProcessAudio(samples, count);
});
```

## Performance Optimization

### Latency Breakdown

Target: <200ms total ASR latency

- Audio buffering: 100-500ms (depends on PTT duration)
- Preprocessing: 10-30ms
- Model inference: 50-150ms (base model on CPU)
- Post-processing: <5ms

**Optimization Strategies:**

1. **Use GPU** - 5-10x speedup for inference
2. **Quantized models** - 2-3x speedup, minimal accuracy loss
3. **Streaming inference** - Start processing before PTT release (advanced)
4. **Batch size = 1** - Don't wait to accumulate batches

### Memory Management

Whisper models can use 500MB-2GB RAM. Monitor and optimize:

```cpp
void ASRManager::MonitorMemory() {
    PROCESS_MEMORY_COUNTERS_EX pmc;
    GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc));
    
    size_t mem_usage_mb = pmc.WorkingSetSize / (1024 * 1024);
    LOG_DEBUG("Memory usage: " + std::to_string(mem_usage_mb) + " MB");
    
    if (mem_usage_mb > 2048) {
        LOG_WARNING("High memory usage, consider using smaller model");
    }
}
```

## Testing Without Real Audio

**Mock ASR Engine:**

```cpp
class MockASREngine : public IASREngine {
public:
    bool Initialize(const std::string& model_path) override {
        return true;
    }
    
    ASRResult Recognize(const float* audio_samples, size_t sample_count) override {
        // Simulate processing time
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        ASRResult result;
        
        // Return scripted responses based on test scenario
        if (current_test_phrase_ == 0) {
            result.text = "gear down";
            result.confidence = 0.95f;
        } else if (current_test_phrase_ == 1) {
            result.text = "flaps up";
            result.confidence = 0.92f;
        }
        
        current_test_phrase_ = (current_test_phrase_ + 1) % test_phrases_.size();
        result.processing_time = std::chrono::milliseconds(100);
        
        return result;
    }
    
    std::string GetEngineName() const override { return "Mock ASR"; }
    
private:
    std::vector<std::string> test_phrases_ = {
        "gear down", "flaps up", "master arm on", "canopy close"
    };
    int current_test_phrase_ = 0;
};
```

## Implementation Steps

### Step 1: ASR Interface (1 day)
- Define IASREngine interface
- ASRResult structure
- Basic engine factory

### Step 2: Whisper.cpp Integration (3 days)
- Add Whisper.cpp as dependency
- Implement WhisperCppEngine
- Test with sample audio files

### Step 3: ASR Manager (2 days)
- Audio buffering logic
- Activation/deactivation
- Threading for async processing

### Step 4: Event Integration (1 day)
- Connect to PTT events
- Publish ASR results
- Confidence filtering

### Step 5: Optimization (2 days)
- Model quantization
- GPU acceleration
- Latency profiling

### Step 6: Testing (1 day)
- Unit tests with mock engine
- Integration tests with real audio
- Performance benchmarks

## Dependencies

### Required Libraries
- **ONNX Runtime** (1.15+) - For ONNX model inference
  OR
- **Whisper.cpp** - Easier alternative with built-in preprocessing
- **KissFFT** (optional) - For mel spectrogram if using ONNX directly

### Models
- Download pre-converted Whisper ONNX models
- Or convert PyTorch models using conversion scripts

## Testing Strategy

### Unit Tests
```cpp
TEST(ASREngine, Initialize) {
    WhisperCppEngine engine;
    ASSERT_TRUE(engine.Initialize("models/whisper-base.bin"));
    EXPECT_TRUE(engine.IsReady());
}

TEST(ASREngine, Recognition) {
    WhisperCppEngine engine;
    engine.Initialize("models/whisper-base.bin");
    
    std::vector<float> test_audio = LoadWavFile("test_audio/gear_down.wav");
    
    ASRResult result = engine.Recognize(test_audio.data(), test_audio.size());
    
    EXPECT_GT(result.confidence, 0.8f);
    EXPECT_FALSE(result.text.empty());
    EXPECT_LT(result.processing_time.count(), 500);  // <500ms
}
```

### Integration Tests
```cpp
TEST(ASRManager, PTTActivation) {
    ASRManager asr(config, event_bus);
    asr.Initialize();
    
    // Simulate PTT press
    asr.Activate();
    EXPECT_TRUE(asr.IsActive());
    
    // Feed audio
    std::vector<float> audio = LoadWavFile("test_audio/command.wav");
    asr.ProcessAudio(audio.data(), audio.size());
    
    // Simulate PTT release
    bool result_received = false;
    event_bus.Subscribe(EventType::ASR_RESULT, [&](const Event& e) {
        result_received = true;
    });
    
    asr.Deactivate();
    
    // Wait for processing
    std::this_thread::sleep_for(std::chrono::seconds(1));
    EXPECT_TRUE(result_received);
}
```

## Deliverables

1. ✅ IASREngine interface
2. ✅ WhisperCppEngine implementation
3. ✅ ASRManager coordinator
4. ✅ Audio buffering and activation logic
5. ✅ Event integration (PTT, results)
6. ✅ Confidence filtering
7. ✅ Model optimization (quantization, GPU)
8. ✅ Unit and integration tests
9. ✅ Mock engine for testing
10. ✅ Performance profiling

## Success Criteria

- Can transcribe speech with >90% accuracy
- <200ms processing latency (base model)
- Confidence scores are meaningful
- PTT integration works seamlessly
- GPU acceleration functional (if available)
- All tests pass
- Memory usage <1GB for base model

## Known Challenges

### Challenge: First Recognition Slow
**Cause:** Model loading and JIT compilation  
**Solution:** Warm-up recognition on startup with dummy audio

### Challenge: Background Noise
**Cause:** No noise suppression in basic implementation  
**Solution:** Use Whisper's built-in VAD, or add pre-processing

### Challenge: Accent Variations
**Cause:** Model trained on diverse accents but not all covered  
**Solution:** Allow users to select language variant, fine-tune if needed

## Next Steps

After ASR subsystem is complete:
1. Integrate with Conversation Engine (ASR → Intent)
2. Connect to TTS for full voice loop
3. Add noise suppression (optional)
4. Test with real users for accuracy tuning

---

**Estimated Time:** 10-12 days  
**Priority:** Critical (core of voice pipeline)

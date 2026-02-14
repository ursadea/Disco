# Subsystem 05: TTS (Text-to-Speech)

## Overview

The TTS subsystem converts text to synthesized speech audio for crew responses. It's designed to be engine-agnostic, initially implementing Piper TTS for high-quality, low-latency, offline voice synthesis with multiple voice options for crew personality.

## Responsibilities

1. Load and initialize TTS models/voices
2. Convert text strings to audio samples
3. Support multiple voices (different crew members)
4. Control speaking rate, pitch, volume
5. Queue and manage speech requests (interruption, priorities)
6. Optimize for low latency (<300ms)

## Key Components

### 1. TTS Engine Interface

**Purpose:** Abstract different TTS implementations

**Interface:**
```cpp
struct TTSRequest {
    std::string text;
    std::string voice_id;  // Which crew member is speaking
    float rate;            // Speaking rate (0.5 - 2.0)
    float pitch;           // Pitch adjustment (-12 to +12 semitones)
    float volume;          // Volume (0.0 - 1.0)
    int priority;          // Higher = more important (0-10)
    
    TTSRequest() : rate(1.0f), pitch(0.0f), volume(1.0f), priority(5) {}
};

struct TTSResult {
    std::vector<float> audio_samples;
    int sample_rate;
    std::chrono::milliseconds generation_time;
    
    bool IsValid() const { return !audio_samples.empty(); }
    float GetDuration() const { 
        return audio_samples.size() / static_cast<float>(sample_rate); 
    }
};

class ITTSEngine {
public:
    virtual ~ITTSEngine() = default;
    
    virtual bool Initialize(const std::string& model_path) = 0;
    virtual void Shutdown() = 0;
    
    virtual TTSResult Synthesize(const TTSRequest& request) = 0;
    virtual TTSResult SynthesizeAsync(const TTSRequest& request) = 0;
    
    virtual bool IsReady() const = 0;
    virtual std::string GetEngineName() const = 0;
    
    // Voice management
    virtual bool LoadVoice(const std::string& voice_id, const std::string& voice_path) = 0;
    virtual std::vector<std::string> GetAvailableVoices() const = 0;
    virtual bool SetDefaultVoice(const std::string& voice_id) = 0;
};
```

### 2. Piper TTS Engine Implementation

**Purpose:** Concrete implementation using Piper (ONNX-based neural TTS)

**Interface:**
```cpp
class PiperTTSEngine : public ITTSEngine {
public:
    PiperTTSEngine();
    ~PiperTTSEngine() override;
    
    bool Initialize(const std::string& model_path) override;
    void Shutdown() override;
    
    TTSResult Synthesize(const TTSRequest& request) override;
    TTSResult SynthesizeAsync(const TTSRequest& request) override;
    
    bool IsReady() const override { return !voice_models_.empty(); }
    std::string GetEngineName() const override { return "Piper-TTS"; }
    
    bool LoadVoice(const std::string& voice_id, const std::string& voice_path) override;
    std::vector<std::string> GetAvailableVoices() const override;
    bool SetDefaultVoice(const std::string& voice_id) override;
    
private:
    struct VoiceModel {
        std::unique_ptr<Ort::Session> session;
        std::string model_path;
        int sample_rate;
        nlohmann::json config;
    };
    
    TTSResult SynthesizeWithVoice(const std::string& text, const std::string& voice_id,
                                  float rate, float pitch);
    
    std::vector<int64_t> TextToPhonemes(const std::string& text, const VoiceModel& voice);
    std::vector<float> PhonemesToAudio(const std::vector<int64_t>& phonemes, 
                                       const VoiceModel& voice);
    std::vector<float> ApplyProsody(const std::vector<float>& audio, float rate, float pitch);
    
    std::unique_ptr<Ort::Env> onnx_env_;
    std::map<std::string, VoiceModel> voice_models_;
    std::string default_voice_;
    
    std::mutex synthesis_mutex_;
};
```

**Initialization:**
```cpp
bool PiperTTSEngine::Initialize(const std::string& model_path) {
    LOG_INFO("Initializing Piper TTS engine");
    
    try {
        // Create ONNX Runtime environment
        onnx_env_ = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "PiperTTS");
        
        LOG_INFO("Piper TTS engine initialized successfully");
        return true;
    }
    catch (const std::exception& e) {
        LOG_ERROR("Failed to initialize Piper TTS: " + std::string(e.what()));
        return false;
    }
}

bool PiperTTSEngine::LoadVoice(const std::string& voice_id, const std::string& voice_path) {
    LOG_INFO("Loading TTS voice: " + voice_id + " from " + voice_path);
    
    try {
        VoiceModel voice;
        
        // Load model config (JSON)
        std::string config_path = voice_path + ".json";
        std::ifstream config_file(config_path);
        if (!config_file.is_open()) {
            LOG_ERROR("Failed to open voice config: " + config_path);
            return false;
        }
        
        config_file >> voice.config;
        voice.sample_rate = voice.config.value("audio", nlohmann::json::object())
                                       .value("sample_rate", 22050);
        
        // Load ONNX model
        Ort::SessionOptions session_options;
        session_options.SetIntraOpNumThreads(2);
        session_options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
        
#ifdef _WIN32
        std::wstring wide_path = std::wstring(voice_path.begin(), voice_path.end());
        voice.session = std::make_unique<Ort::Session>(*onnx_env_, wide_path.c_str(), session_options);
#else
        voice.session = std::make_unique<Ort::Session>(*onnx_env_, voice_path.c_str(), session_options);
#endif
        
        voice.model_path = voice_path;
        voice_models_[voice_id] = std::move(voice);
        
        if (default_voice_.empty()) {
            default_voice_ = voice_id;
        }
        
        LOG_INFO("Voice loaded successfully: " + voice_id);
        return true;
    }
    catch (const std::exception& e) {
        LOG_ERROR("Failed to load voice " + voice_id + ": " + std::string(e.what()));
        return false;
    }
}
```

**Synthesis:**
```cpp
TTSResult PiperTTSEngine::Synthesize(const TTSRequest& request) {
    auto start_time = std::chrono::steady_clock::now();
    
    TTSResult result;
    result.sample_rate = 22050;
    
    std::string voice_id = request.voice_id.empty() ? default_voice_ : request.voice_id;
    
    if (voice_models_.find(voice_id) == voice_models_.end()) {
        LOG_ERROR("Voice not found: " + voice_id);
        return result;
    }
    
    try {
        std::lock_guard<std::mutex> lock(synthesis_mutex_);
        
        const VoiceModel& voice = voice_models_[voice_id];
        result.sample_rate = voice.sample_rate;
        
        // 1. Text to phonemes
        std::vector<int64_t> phonemes = TextToPhonemes(request.text, voice);
        
        // 2. Phonemes to audio
        std::vector<float> audio = PhonemesToAudio(phonemes, voice);
        
        // 3. Apply prosody (rate, pitch)
        if (request.rate != 1.0f || request.pitch != 0.0f) {
            audio = ApplyProsody(audio, request.rate, request.pitch);
        }
        
        // 4. Apply volume
        if (request.volume != 1.0f) {
            for (float& sample : audio) {
                sample *= request.volume;
            }
        }
        
        result.audio_samples = std::move(audio);
        
        auto end_time = std::chrono::steady_clock::now();
        result.generation_time = std::chrono::duration_cast<std::chrono::milliseconds>(
            end_time - start_time);
        
        LOG_DEBUG("TTS generated " + std::to_string(result.GetDuration()) + 
                 "s of audio in " + std::to_string(result.generation_time.count()) + "ms");
    }
    catch (const std::exception& e) {
        LOG_ERROR("TTS synthesis failed: " + std::string(e.what()));
    }
    
    return result;
}

std::vector<int64_t> PiperTTSEngine::TextToPhonemes(const std::string& text, 
                                                     const VoiceModel& voice) {
    // Piper uses phoneme IDs as input
    // This requires a text-to-phoneme converter (G2P)
    // Simplified: use eSpeak-ng or similar
    
    std::vector<int64_t> phoneme_ids;
    
    // Call eSpeak-ng or use built-in phonemizer
    std::string phoneme_string = ConvertTextToPhonemes(text);
    
    // Convert phoneme string to IDs based on voice config
    auto phoneme_map = voice.config["phoneme_id_map"];
    for (char c : phoneme_string) {
        std::string key(1, c);
        if (phoneme_map.contains(key)) {
            phoneme_ids.push_back(phoneme_map[key].get<int64_t>());
        }
    }
    
    return phoneme_ids;
}

std::vector<float> PiperTTSEngine::PhonemesToAudio(const std::vector<int64_t>& phonemes,
                                                    const VoiceModel& voice) {
    // Run ONNX model inference
    Ort::MemoryInfo memory_info = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    
    // Input tensor
    std::vector<int64_t> input_shape = {1, static_cast<int64_t>(phonemes.size())};
    Ort::Value input_tensor = Ort::Value::CreateTensor<int64_t>(
        memory_info, 
        const_cast<int64_t*>(phonemes.data()),
        phonemes.size(),
        input_shape.data(),
        input_shape.size()
    );
    
    // Run inference
    const char* input_names[] = {"input"};
    const char* output_names[] = {"output"};
    
    auto output_tensors = voice.session->Run(
        Ort::RunOptions{nullptr},
        input_names,
        &input_tensor,
        1,
        output_names,
        1
    );
    
    // Extract audio
    float* output_data = output_tensors[0].GetTensorMutableData<float>();
    auto output_shape = output_tensors[0].GetTensorTypeAndShapeInfo().GetShape();
    size_t audio_length = output_shape[output_shape.size() - 1];
    
    std::vector<float> audio(output_data, output_data + audio_length);
    return audio;
}
```

**Prosody Adjustment:**
```cpp
std::vector<float> PiperTTSEngine::ApplyProsody(const std::vector<float>& audio, 
                                                float rate, float pitch) {
    std::vector<float> modified_audio;
    
    // Rate adjustment (time stretching)
    if (rate != 1.0f) {
        // Use WSOLA (Waveform Similarity Overlap-Add) or similar
        modified_audio = TimeStretch(audio, rate);
    } else {
        modified_audio = audio;
    }
    
    // Pitch adjustment (formant shifting)
    if (pitch != 0.0f) {
        modified_audio = PitchShift(modified_audio, pitch);
    }
    
    return modified_audio;
}

// Simplified time stretching (use library like SoundTouch for production)
std::vector<float> TimeStretch(const std::vector<float>& audio, float rate) {
    size_t new_length = static_cast<size_t>(audio.size() / rate);
    std::vector<float> stretched(new_length);
    
    for (size_t i = 0; i < new_length; ++i) {
        float src_pos = i * rate;
        size_t src_idx = static_cast<size_t>(src_pos);
        float frac = src_pos - src_idx;
        
        if (src_idx + 1 < audio.size()) {
            stretched[i] = audio[src_idx] * (1.0f - frac) + audio[src_idx + 1] * frac;
        }
    }
    
    return stretched;
}
```

### 3. TTS Manager

**Purpose:** High-level orchestration of TTS synthesis and playback

**Interface:**
```cpp
class TTSManager {
public:
    TTSManager(ConfigManager& config, EventBus& event_bus, AudioManager& audio);
    ~TTSManager();
    
    bool Initialize();
    void Shutdown();
    
    // Speech generation and playback
    void Speak(const std::string& text, const std::string& voice_id = "");
    void SpeakWithPriority(const TTSRequest& request);
    
    void Stop();  // Stop current speech
    void Pause();
    void Resume();
    
    bool IsSpeaking() const;
    
    // Voice management
    bool LoadVoice(const std::string& voice_id, const std::string& voice_path);
    void SetDefaultVoice(const std::string& voice_id);
    std::vector<std::string> GetAvailableVoices() const;
    
    // Crew personality mapping
    void SetCrewVoice(const std::string& crew_role, const std::string& voice_id);
    std::string GetCrewVoice(const std::string& crew_role) const;
    
private:
    void ProcessQueue();
    void OnSynthesisComplete(const TTSResult& result);
    
    ConfigManager& config_;
    EventBus& event_bus_;
    AudioManager& audio_;
    
    std::unique_ptr<ITTSEngine> engine_;
    
    // Request queue (priority queue)
    struct RequestCompare {
        bool operator()(const TTSRequest& a, const TTSRequest& b) const {
            return a.priority < b.priority;
        }
    };
    std::priority_queue<TTSRequest, std::vector<TTSRequest>, RequestCompare> request_queue_;
    std::mutex queue_mutex_;
    std::condition_variable queue_cv_;
    
    // Processing thread
    std::unique_ptr<std::thread> worker_thread_;
    std::atomic<bool> running_;
    std::atomic<bool> is_speaking_;
    
    // Crew voice mapping
    std::map<std::string, std::string> crew_voices_;  // "pilot" -> "voice_male_1"
};
```

**Implementation:**
```cpp
bool TTSManager::Initialize() {
    LOG_INFO("Initializing TTS Manager...");
    
    // Create engine
    std::string engine_type = config_.Get<std::string>("tts.engine", "piper");
    
    if (engine_type == "piper") {
        engine_ = std::make_unique<PiperTTSEngine>();
    }
    // Add other engines...
    else {
        LOG_ERROR("Unknown TTS engine: " + engine_type);
        return false;
    }
    
    if (!engine_->Initialize("")) {
        LOG_ERROR("Failed to initialize TTS engine");
        return false;
    }
    
    // Load voices from config
    auto voices = config_.Get<nlohmann::json>("tts.voices", nlohmann::json::array());
    for (const auto& voice_config : voices) {
        std::string voice_id = voice_config["id"];
        std::string voice_path = voice_config["path"];
        
        if (!engine_->LoadVoice(voice_id, voice_path)) {
            LOG_WARNING("Failed to load voice: " + voice_id);
        }
    }
    
    // Set default voice
    std::string default_voice = config_.Get<std::string>("tts.default_voice", "");
    if (!default_voice.empty()) {
        engine_->SetDefaultVoice(default_voice);
    }
    
    // Load crew voice mappings
    auto crew_mapping = config_.Get<nlohmann::json>("tts.crew_voices", nlohmann::json::object());
    for (auto it = crew_mapping.begin(); it != crew_mapping.end(); ++it) {
        crew_voices_[it.key()] = it.value();
    }
    
    // Start worker thread
    running_ = true;
    worker_thread_ = std::make_unique<std::thread>([this]() {
        ProcessQueue();
    });
    
    LOG_INFO("TTS Manager initialized successfully");
    return true;
}

void TTSManager::Speak(const std::string& text, const std::string& voice_id) {
    TTSRequest request;
    request.text = text;
    request.voice_id = voice_id;
    request.priority = 5;  // Normal priority
    
    SpeakWithPriority(request);
}

void TTSManager::SpeakWithPriority(const TTSRequest& request) {
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        request_queue_.push(request);
    }
    queue_cv_.notify_one();
    
    LOG_DEBUG("TTS request queued: '" + request.text + "' (priority: " + 
             std::to_string(request.priority) + ")");
}

void TTSManager::ProcessQueue() {
    while (running_) {
        TTSRequest request;
        
        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            queue_cv_.wait(lock, [this] { 
                return !request_queue_.empty() || !running_; 
            });
            
            if (!running_ && request_queue_.empty()) break;
            
            request = request_queue_.top();
            request_queue_.pop();
        }
        
        // Synthesize
        is_speaking_ = true;
        
        Event evt_start;
        evt_start.type = EventType::TTS_STARTED;
        evt_start.data = std::make_any<std::string>(request.text);
        event_bus_.Publish(evt_start);
        
        TTSResult result = engine_->Synthesize(request);
        
        if (result.IsValid()) {
            // Play audio
            audio_.PlayAudio(result.audio_samples);
            
            // Wait for playback to finish
            while (audio_.IsPlaying() && running_) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
        }
        
        is_speaking_ = false;
        
        Event evt_complete;
        evt_complete.type = EventType::TTS_COMPLETE;
        event_bus_.Publish(evt_complete);
    }
}

void TTSManager::Stop() {
    // Clear queue
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        while (!request_queue_.empty()) {
            request_queue_.pop();
        }
    }
    
    // Stop playback
    audio_.StopPlayback();
    
    is_speaking_ = false;
    LOG_DEBUG("TTS stopped");
}

void TTSManager::SetCrewVoice(const std::string& crew_role, const std::string& voice_id) {
    crew_voices_[crew_role] = voice_id;
    LOG_INFO("Crew voice set: " + crew_role + " -> " + voice_id);
}

std::string TTSManager::GetCrewVoice(const std::string& crew_role) const {
    auto it = crew_voices_.find(crew_role);
    if (it != crew_voices_.end()) {
        return it->second;
    }
    return "";  // Use default
}
```

### 4. Crew Personality Voices

**Configuration (config.json):**
```json
{
  "tts": {
    "engine": "piper",
    "default_voice": "jester_default",
    "voices": [
      {
        "id": "jester_default",
        "path": "data/voices/en_US-lessac-medium.onnx",
        "description": "Professional male voice for WSO/RIO"
      },
      {
        "id": "jester_casual",
        "path": "data/voices/en_US-ryan-medium.onnx",
        "description": "Casual male voice for informal responses"
      },
      {
        "id": "pilot_calm",
        "path": "data/voices/en_US-joe-medium.onnx",
        "description": "Calm male voice for pilot confirmations"
      }
    ],
    "crew_voices": {
      "jester": "jester_default",
      "rio": "jester_default",
      "wso": "jester_default",
      "pilot": "pilot_calm"
    },
    "speaking_rate": 1.0,
    "output_volume": 0.8
  }
}
```

**Usage:**
```cpp
// Jester (WSO) speaks
std::string jester_voice = tts_manager.GetCrewVoice("jester");
TTSRequest request;
request.text = "Roger, setting up the radar";
request.voice_id = jester_voice;
request.priority = 7;  // High priority
tts_manager.SpeakWithPriority(request);
```

### 5. Text Preprocessing

Clean and normalize text before synthesis:

```cpp
std::string PreprocessText(const std::string& text) {
    std::string processed = text;
    
    // Expand abbreviations
    processed = ReplaceAll(processed, "DCS", "D C S");
    processed = ReplaceAll(processed, "WSO", "wizzo");
    processed = ReplaceAll(processed, "RIO", "rio");
    processed = ReplaceAll(processed, "AAA", "triple A");
    processed = ReplaceAll(processed, "SAM", "sam");
    
    // Numbers to words
    processed = ReplaceAll(processed, "F-4E", "F four E");
    processed = ReplaceAll(processed, "F-14", "F fourteen");
    processed = ReplaceAll(processed, "MiG-21", "mig twenty-one");
    
    // Clean up
    processed = RemoveExcessiveWhitespace(processed);
    
    return processed;
}
```

## Performance Optimization

### Target Latency: <300ms

**Breakdown:**
- Text preprocessing: <5ms
- Phoneme conversion: 10-20ms
- Neural synthesis: 100-200ms (depends on text length and model)
- Audio processing: 10-50ms

**Optimization Strategies:**

1. **Use quantized models** - INT8 models are 2-3x faster
2. **GPU acceleration** - 5-10x speedup for longer texts
3. **Preload common phrases** - Cache "Roger", "Check", "Wilco"
4. **Streaming synthesis** - Start playback before complete generation

**Phrase Caching:**
```cpp
class PhraseCache {
public:
    void CachePhrase(const std::string& text, const std::vector<float>& audio) {
        std::lock_guard<std::mutex> lock(mutex_);
        cache_[text] = audio;
    }
    
    bool GetCached(const std::string& text, std::vector<float>& audio) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = cache_.find(text);
        if (it != cache_.end()) {
            audio = it->second;
            return true;
        }
        return false;
    }
    
private:
    std::map<std::string, std::vector<float>> cache_;
    std::mutex mutex_;
};

// In TTSManager::Initialize()
void PreloadCommonPhrases() {
    std::vector<std::string> common = {
        "Roger", "Check", "Wilco", "Negative", "Affirmative",
        "Say again", "Copy that", "Ready"
    };
    
    for (const auto& phrase : common) {
        TTSRequest req;
        req.text = phrase;
        TTSResult result = engine_->Synthesize(req);
        phrase_cache_.CachePhrase(phrase, result.audio_samples);
    }
    
    LOG_INFO("Preloaded " + std::to_string(common.size()) + " common phrases");
}
```

## Testing Without Full TTS

**Mock TTS Engine:**
```cpp
class MockTTSEngine : public ITTSEngine {
public:
    bool Initialize(const std::string& model_path) override {
        return true;
    }
    
    TTSResult Synthesize(const TTSRequest& request) override {
        // Generate simple beep or silence
        TTSResult result;
        result.sample_rate = 22050;
        result.generation_time = std::chrono::milliseconds(50);
        
        // 0.5 second of silence
        result.audio_samples.resize(11025, 0.0f);
        
        LOG_INFO("Mock TTS: '" + request.text + "'");
        
        return result;
    }
    
    std::string GetEngineName() const override { return "Mock TTS"; }
};
```

## Implementation Steps

### Step 1: TTS Interface (1 day)
- Define ITTSEngine interface
- TTSRequest and TTSResult structures
- Basic engine factory

### Step 2: Piper Integration (3 days)
- Add Piper dependencies
- Implement PiperTTSEngine
- Test with sample text

### Step 3: TTS Manager (2 days)
- Request queue with priorities
- Worker thread for synthesis
- Event integration

### Step 4: Voice Loading (1 day)
- Multi-voice support
- Crew personality mapping
- Configuration

### Step 5: Audio Playback Integration (1 day)
- Connect TTS output to AudioManager
- Synchronous and async playback

### Step 6: Optimization (2 days)
- Phrase caching
- Model quantization
- Latency profiling

### Step 7: Testing (1 day)
- Unit tests with mock
- Integration tests
- Voice quality evaluation

## Dependencies

### Required Libraries
- **Piper TTS** - Neural TTS engine
- **ONNX Runtime** - For Piper models
- **eSpeak-ng** (optional) - For phoneme conversion

### Models & Voices
- Download Piper voice models from official repository
- Typically 10-50MB per voice

## Testing Strategy

### Unit Tests
```cpp
TEST(TTSEngine, VoiceLoading) {
    PiperTTSEngine engine;
    engine.Initialize("");
    
    ASSERT_TRUE(engine.LoadVoice("test_voice", "data/voices/test.onnx"));
    
    auto voices = engine.GetAvailableVoices();
    EXPECT_EQ(voices.size(), 1);
    EXPECT_EQ(voices[0], "test_voice");
}

TEST(TTSEngine, Synthesis) {
    PiperTTSEngine engine;
    engine.Initialize("");
    engine.LoadVoice("test", "data/voices/en_US-lessac-medium.onnx");
    
    TTSRequest request;
    request.text = "Roger, gear down";
    request.voice_id = "test";
    
    TTSResult result = engine.Synthesize(request);
    
    EXPECT_TRUE(result.IsValid());
    EXPECT_GT(result.audio_samples.size(), 0);
    EXPECT_GT(result.GetDuration(), 0.5f);  // At least 0.5 seconds
    EXPECT_LT(result.generation_time.count(), 500);  // <500ms
}
```

### Integration Tests
```cpp
TEST(TTSManager, SpeakAndPlay) {
    TTSManager tts(config, event_bus, audio_manager);
    tts.Initialize();
    
    bool tts_complete = false;
    event_bus.Subscribe(EventType::TTS_COMPLETE, [&](const Event&) {
        tts_complete = true;
    });
    
    tts.Speak("Test phrase");
    
    // Wait for completion
    for (int i = 0; i < 50 && !tts_complete; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    EXPECT_TRUE(tts_complete);
}
```

## Deliverables

1. ✅ ITTSEngine interface
2. ✅ PiperTTSEngine implementation
3. ✅ TTSManager coordinator
4. ✅ Priority queue for requests
5. ✅ Multi-voice support
6. ✅ Crew personality mapping
7. ✅ Text preprocessing
8. ✅ Phrase caching
9. ✅ Integration with AudioManager
10. ✅ Unit and integration tests

## Success Criteria

- Can synthesize natural-sounding speech
- <300ms latency for short phrases
- Multiple voices available
- Crew voices configurable
- Priority system works
- Can interrupt current speech
- All tests pass
- Voice quality is acceptable for immersion

## Known Issues & Mitigations

### Issue: Robotic Voice Quality
**Cause:** Low-quality model or poor text preprocessing  
**Mitigation:** Use higher-quality Piper models (medium/high quality)

### Issue: Mispronunciations
**Cause:** Phoneme conversion errors  
**Mitigation:** Add pronunciation dictionary, preprocess abbreviations

### Issue: Long Latency for Long Text
**Cause:** Neural synthesis is proportional to output length  
**Mitigation:** Break into sentences, stream synthesis

## Next Steps

After TTS subsystem is complete:
1. Complete voice loop: ASR → Intent → TTS → Audio
2. Test with ConversationManager
3. Add personality variations (urgency, calm, etc.)
4. Tune voice parameters for realism

---

**Estimated Time:** 11-13 days  
**Priority:** Critical (completes voice pipeline)


## Text-Mode Implementation

### Why Text-Mode?
The Piper model with `phoneme_type: text` operates directly on characters, eliminating:
- eSpeak-ng dependency
- Complex G2P conversion
- Manual phoneme dictionaries
- IPA symbol handling

### Pipeline
```text
Text ? Normalize ? Character?ID ? ONNX ? Audio
```

# src/audio - Voice and Audio

## Key Files (PREFER)
- `voice_manager.h/cpp` - Modern voice wrapper

## Legacy (Avoid)
- `src/asr/ASRManager.*`, `src/tts/TTSManager.*` (uses JESTER_* macros)

## Essential Patterns

**Initialization:**
```cpp
#ifdef DISCO_BUILD_AUDIO
voiceManager_ = std::make_unique<VoiceManager>("models/asr/...", "models/tts/...");
voiceManager_->Initialize();
voiceManager_->SetTranscriptCallback([](const std::string& text) { ... });
#endif
// MUST link disco_voice_engine in CMakeLists.txt
```

**ASR:**
```cpp
voiceManager_->StartListening();
voiceManager_->SetTranscriptCallback([](const std::string& text) {
    intentPipeline_->ProcessText(text);
});
```

**TTS (async):**
```cpp
voiceManager_->Speak("Landing gear down");  // Returns immediately
```

**Config:**
```json
{"audio": {"asr_model": "...", "tts_model": "...", "sample_rate": 16000}}
```

## Common Errors
❌ Missing disco_voice_engine → unresolved DiscoASR/DiscoTTS symbols
❌ Using `#ifdef JESTER_BUILD_AUDIO`
✅ Link disco_voice_engine, use `#ifdef DISCO_BUILD_AUDIO`

## Dependencies
- disco_voice_engine (REQUIRED)
- miniaudio (header-only)
- Sherpa-ONNX backend

## Current Issues
- Multiple voice architectures (use voice_manager only)
- TTSManager has JESTER_* guards (avoid)

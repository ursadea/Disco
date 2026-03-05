---
applyTo: ["src/audio/**/*.cpp", "src/audio/**/*.h"]
---
# Audio Implementation
* **Modern API Only:** Use `voice_manager.*` wrapping `voice_engine`. NEVER use legacy `src/asr` or `src/tts` headers.
* **Guards:** Wrap voice logic in `#ifdef DISCO_BUILD_AUDIO`.
* **Execution:** TTS is asynchronous; never block the main thread waiting for speech completion. Use callbacks for sequential logic.
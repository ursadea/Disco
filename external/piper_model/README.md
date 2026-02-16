# Deprecated - Piper Model Files

These files are no longer used. Voice synthesis is now provided by Lean JVE.

See: [docs/jve/JVE_QUICK_START.md](../../docs/jve/JVE_QUICK_START.md)

These files can be deleted after JVE integration is complete.

## Migration Notes

The Piper TTS implementation was incomplete and has been removed. The Lean Jester Voice Engine (JVE) provides:
- Complete TTS functionality with custom phonemizer
- ASR (Automatic Speech Recognition) via Whisper
- VAD (Voice Activity Detection) via Silero
- All necessary audio processing components

JVE will download and manage its own model files automatically.

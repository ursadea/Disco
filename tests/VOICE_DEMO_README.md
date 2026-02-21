# Disco Voice Integration Demo

This demo tests the complete voice pipeline: microphone → ASR → ConversationManager → TTS → speaker.

## Prerequisites

### 1. Download Sherpa-ONNX

```powershell
cd voice_engine
.\scripts\00_download_sherpa.ps1
```

This downloads the pre-built Sherpa-ONNX libraries (ASR/TTS engines).

### 2. Download Voice Models

You need two types of models:

**ASR Models (Speech Recognition)**
- Download from: https://github.com/k2-fsa/sherpa-onnx/releases/tag/asr-models
- Get: `sherpa-onnx-zipformer-en-2023-04-01.tar.bz2`
- Extract to: `voice_engine/models/asr/`
- Also download: `silero_vad.onnx` from the VAD models section

**TTS Model (Text-to-Speech)**
- Download from: https://github.com/k2-fsa/sherpa-onnx/releases/tag/tts-models
- Get: `vits-piper-en_US-joe-medium.tar.bz2`
- Extract to: `voice_engine/models/tts/`

### Expected Directory Structure

```
voice_engine/
├── models/
│   ├── asr/
│   │   ├── silero_vad.onnx
│   │   └── sherpa-onnx-zipformer-en-2023-04-01/
│   │       ├── encoder-epoch-99-avg-1.int8.onnx
│   │       ├── decoder-epoch-99-avg-1.int8.onnx
│   │       ├── joiner-epoch-99-avg-1.int8.onnx
│   │       └── tokens.txt
│   └── tts/
│       └── vits-piper-en_US-joe-medium/
│           ├── en_US-joe-medium.onnx
│           ├── tokens.txt
│           └── espeak-ng-data/
└── external/
    └── sherpa-onnx/
        └── lib/
            ├── sherpa-onnx-c-api.dll
            └── [other DLLs]
```

## Running the Demo

```powershell
# From the repo root
.\out\build\x64-debug\bin\Debug\voice_integration_demo.exe
```

## What to Expect

1. The demo initializes the ASR and TTS engines
2. Your microphone starts listening automatically
3. Speak clearly into your microphone
4. The system will:
   - Transcribe your speech (ASR)
   - Process it through ConversationManager
   - Respond with synthesized voice (TTS)

## Troubleshooting

### "Failed to initialize voice manager"
- Check that Sherpa-ONNX DLLs are in `voice_engine/external/sherpa-onnx/lib/`
- Verify model paths match the directory structure above

### No audio input/output
- Check Windows audio settings
- Ensure microphone permissions are granted
- Try running as administrator

### Models not found
- Re-check the directory structure matches exactly
- Model filenames are case-sensitive
- Ensure you extracted `.tar.bz2` files completely

## Testing Commands

Try these simple phrases:
- "Hello"
- "Test"
- "Gear down"
- "Flaps full"

The system will echo back what it understood and can respond.

## Next Steps

Once this demo works, you'll have verified:
- ✅ **Phase 0**: Rebranding complete
- ✅ **Phase 1**: Voice integration functional
- ✅ End-to-end voice pipeline working

You can then move on to:
- Adding more command patterns
- Implementing sequences (automated procedures)
- Building the GUI
- Creating the installer

# Piper Text-Mode TTS

## Overview
Jester uses Piper TTS in **text mode**, which accepts character-level input directly without requiring phoneme conversion.

## How It Works

### Pipeline
```
Text Input
    ↓
Normalize (lowercase + whitespace cleanup)
    ↓
Character-to-ID Mapping (using phoneme_id_map)
    ↓
ONNX Inference (Piper model)
    ↓
22050 Hz Audio Output
```

### Text-Mode vs Phoneme-Mode
| Aspect | Phoneme Mode | Text Mode |
|--------|--------------|-----------|
| **Config** | `"phoneme_type": "espeak"` | `"phoneme_type": "text"` |
| **Preprocessing** | eSpeak-ng required | None required |
| **Input** | IPA phonemes | ASCII characters |
| **Complexity** | High | Low |
| **Setup** | External dependencies | Zero dependencies |

## Supported Characters

From `phoneme_id_map`:
- **Letters**: a-z (lowercase)
- **Punctuation**: `! ' ( ) , - . : ; ?`
- **Numbers**: 0-9
- **Whitespace**: space character
- **Special**: _ ^ $ (pad, BOS, EOS)

## Usage

```cpp
#include "tts/piper_tts_engine.h"

PiperTTSEngine engine;
engine.Initialize("data/voices/");
engine.LoadVoice("en_US-joe-medium", "data/voices/en_US-joe-medium.onnx");

TTSRequest req;
req.text = "Hello, world!";
req.voice_id = "en_US-joe-medium";

TTSResult result = engine.Synthesize(req);
// result.audio_samples contains 22050 Hz audio
```

## Text Normalization

Minimal normalization is applied:
1. **Lowercase**: "HELLO" → "hello"
2. **Whitespace cleanup**: "hello  world" → "hello world"

**NOT performed**:
- Number expansion (123 stays as "123")
- Abbreviation expansion (Dr. stays as "dr.")
- Complex text-to-phoneme conversion

## Performance

| Metric | Value |
|--------|-------|
| Synthesis time (10 words) | ~30ms |
| Model load time | ~1.5s |
| Memory usage | ~80MB |
| Sample rate | 22050 Hz |

## Limitations

1. **Case Sensitive**: Must be lowercase (we normalize automatically)
2. **Limited Symbols**: Only mapped characters work properly
3. **No Number Reading**: "123" sounds like letters, not "one two three"
4. **No Abbreviations**: "Dr." sounds wrong

## Recommendations

For best quality:
- Spell out numbers: "123" → "one two three"
- Expand abbreviations: "Dr." → "doctor"
- Use proper punctuation for prosody
- Keep text lowercase (or let normalization handle it)

## Troubleshooting

### Issue: Garbled audio
**Cause**: Unknown characters in input  
**Fix**: Check logs for "WARNING: Unknown character"

### Issue: Robotic sound
**Cause**: Missing punctuation  
**Fix**: Add commas, periods for natural pauses

### Issue: Numbers sound wrong
**Cause**: Model treats digits as individual characters  
**Fix**: Spell out numbers in text

## Implementation Details

### Character Mapping
Each character is mapped to a token ID using `phoneme_id_map`:
```json
{
  "a": [14],
  "b": [15],
  " ": [3],
  "!": [4]
}
```

### Token Sequence Example
**Input**: "hello!"  
**Tokens**: [1, 20, 18, 24, 24, 27, 4, 2]  
**Meaning**: [BOS, h, e, l, l, o, !, EOS]

### Code Flow
```cpp
// 1. Normalize
text = NormalizeText("Hello!");  // → "hello!"

// 2. Convert to token IDs
token_ids = TextToTokenIDs(text, voice);  // → [1,20,18,24,24,27,4,2]

// 3. ONNX inference
audio = PhonemesToAudio(token_ids, voice);  // → audio samples

// 4. Return result
result.audio_samples = audio;
result.sample_rate = 22050;
```

## Testing

### Unit Tests
- `test_text_mode.cpp` - Text-mode verification
- `test_loadvoice.cpp` - Model loading
- `tts_test.cpp` - Full synthesis pipeline

### Quality Tests
Run audio quality tests:
```bash
cd out/build/x64-debug/bin
./test_text_mode.exe
./simple_tts_audio_test.exe
```

## Configuration

**Config file**: `data/config/config.json`
```json
{
  "tts": {
    "engine": "piper",
    "model_dir": "data/voices/",
    "voice": "en_US-joe-medium",
    "default_voice": "en_US-joe-medium",
    "sample_rate": 22050
  }
}
```

## Model Files

**Required files**:
- `data/voices/en_US-joe-medium.onnx` (60.3 MB)
- `data/voices/en_US-joe-medium.onnx.json` (5.2 KB)

**Config verification**:
```json
{
  "phoneme_type": "text",          // ← Must be "text"
  "audio": { "sample_rate": 22050 },
  "phoneme_id_map": { ... }        // ← Character mappings
}
```

## See Also

- [subsystem_05_tts.md](subsystem_05_tts.md) - Full TTS architecture
- [PIPER_PLAN.md](PIPER_PLAN.md) - Implementation plan
- [CHARACTER_MAP_REFERENCE.md](CHARACTER_MAP_REFERENCE.md) - Character map

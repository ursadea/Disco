# Conversation & Intent Engine

## Quick Start

### Running the Demo

```bash
# Build
cmake --build build

# Run the conversation demo
./build/bin/conversation_demo
```

### Basic Usage

```cpp
#include "conversation/conversation_subsystem.h"

// Create and initialize
jester::ConversationSubsystem conversation;
conversation.Initialize();

// Load patterns
conversation.LoadPatterns("data/patterns/common_patterns.json",
                         "data/patterns/f4e_commands.json");

// Register command handler
conversation.RegisterIntentHandler(Intent::Type::COMMAND, 
    [](const Intent& intent) {
        const auto& cmd = static_cast<const CommandIntent&>(intent);
        std::cout << "Execute: " << cmd.command_name << "\n";
    });

// Process speech
conversation.ProcessSpeech("gear down", 1.0f);
```

## Pattern Format

### Command Pattern

```json
{
  "regex": "gear\\s+(up|down)",
  "intent_type": "command",
  "command": "gear",
  "param_mapping": {
    "1": "position"
  },
  "confidence": 0.95,
  "priority": 1.2,
  "description": "Landing gear control"
}
```

### Query Pattern

```json
{
  "regex": "what('s| is)\\s+my\\s+fuel",
  "intent_type": "query",
  "query_type": "state",
  "subject": "fuel",
  "confidence": 0.95,
  "priority": 1.0
}
```

## Supported Commands (F-4E Phantom II)

### Flight Controls
- `gear up/down`
- `flaps up/down/auto/maneuvering`
- `speed brake in/out`
- `hook up/down`

### Lights
- `landing lights on/off`
- `nav lights on/off`
- `taxi lights on/off`
- `lights on/off` (generic)

### Canopy & Systems
- `canopy open/close`
- `master arm on/off`
- `throttle increase/decrease/full/idle`

### Sequences
- `start engines`
- `shutdown engines`
- `run preflight checklist`

### Queries
- `what's my fuel?`
- `what's my altitude?`
- `what's my speed?`
- `what's my heading?`

### Common Responses
- `check/roger/yes/affirmative` (confirmation)
- `no/negative` (negation)
- `cancel/wait/stop` (correction)
- `help` (get available commands)

## Architecture

```
ConversationSubsystem
├── PatternMatcher (regex-based matching)
├── ConversationContext (state tracking)
├── IntentResolver (context-aware resolution)
├── ConversationManager (orchestration)
└── PatternLoader (JSON patterns)
```

## Context Awareness

The system uses context to improve intent resolution:

- **Checklist Mode**: "check" → ChecklistResponseIntent
- **Awaiting Confirmation**: Boosts confidence for yes/no
- **Low ASR Confidence**: Requests repetition
- **Unknown Commands**: Provides helpful error messages

## Adding New Patterns

1. Edit `data/patterns/f4e_commands.json` (or create new file)
2. Add pattern with regex, intent type, and extractors
3. Reload patterns or restart application

Example:

```json
{
  "regex": "eject",
  "intent_type": "command",
  "command": "eject",
  "confidence": 0.99,
  "priority": 2.0,
  "description": "Emergency ejection"
}
```

## Testing

Run the interactive demo:

```bash
./build/bin/conversation_demo
```

Try these commands:
- "gear down"
- "what's my fuel"
- "roger"
- "lights on"
- "help"

## Integration

### With ASR (Future)

```cpp
// When ASR produces text
asr->SetCallback([&conversation](const std::string& text, float confidence) {
    conversation.ProcessSpeech(text, confidence);
});
```

### With TTS (Future)

```cpp
// Register TTS callback
conversation.RegisterResponseCallback([&tts](const std::string& text) {
    tts.Speak(text);
});
```

### With Mode Controllers (Future)

```cpp
// Register command handler that routes to mode controller
conversation.RegisterIntentHandler(Intent::Type::COMMAND,
    [&modes](const Intent& intent) {
        modes.GetActiveMode()->ExecuteCommand(intent);
    });
```

## Files

- `src/conversation/*.h/cpp` - Core conversation engine
- `data/patterns/*.json` - Pattern definitions
- `tests/conversation_demo.cpp` - Interactive demo

## Performance

- Pattern matching: < 1ms per utterance
- Memory usage: < 15 KB
- Thread-safe: Yes
- Real-time: Yes

## See Also

- `CONVERSATION_SUBSYSTEM_SUMMARY.md` - Full implementation details
- `docs/subsystem_06_conversation.md` - Original design document

# src/conversation - Intent and Conversation Pipeline

## Key Files (PREFER Phrase-Based)
- `PhraseResolver.h/cpp` - Maps phrases to intents
- `IntentPipeline.h/cpp` - Intent routing
- `IntentResolver.h/cpp` - Intent type resolution

## Pattern-Based (exists but prefer phrase for new features)
- `PatternMatcher.h/cpp`, `ConversationManager.h/cpp`

## Intent Types
Control, RunSequence, RunChecklist, Query, ChangeMode, Unknown

## Intent Structure
```cpp
struct Intent {
    IntentType type;
    std::string intent, controlId, sequenceId, checklistId, query;
    float confidence;  // 0.0-1.0
};
```

## Essential Patterns

**Phrase Resolution:**
```cpp
PhraseResolver resolver;
resolver.LoadPhrases("data/intents/");
Intent intent = resolver.ResolvePhrase("lower landing gear");
// Returns: {type: Control, controlId: "LANDING_GEAR_DOWN", confidence: 0.9}
```

**Processing:**
```cpp
void IntentPipeline::ProcessText(const std::string& text) {
    Intent intent = phraseResolver_->ResolvePhrase(text);
    DISCO_LOG_DEBUG("Intent: {}, confidence: {}", intent.intent, intent.confidence);
    ProcessIntent(intent);
}

void IntentPipeline::ProcessIntent(const Intent& intent) {
    switch (intent.type) {
        case Control: RouteToMode(intent); break;
        case RunSequence: ExecuteSequence(intent); break;
        case RunChecklist: StartChecklist(intent); break;
        // ...
    }
}
```

**Validation:**
```cpp
if (intent.confidence < 0.5f) {
    voiceManager_->Speak("I'm not sure. Can you repeat?");
    return;
}
// Validate required fields based on type
if (intent.type == Control && intent.controlId.empty()) return;
```

## Intent JSON Format
```json
{
    "pattern": "lower|drop landing gear",
    "intent": "control_landing_gear",
    "type": "control",
    "controlId": "LANDING_GEAR_DOWN",
    "confidence": 0.9
}
```

## Pattern Matching
```cpp
"lower|drop|extend landing gear"  // Pipe = alternatives
// Matches: "lower landing gear", "drop landing gear", "extend landing gear"
```

## Integration
- Voice → Intent Pipeline: `voiceManager_->SetTranscriptCallback(...)`
- Pipeline → Mode: `modeController_->ProcessIntent(intent)`
- UI Debug: Emit `IntentProcessed` events

## Critical Alignment
Intent controlId must match command table and aircraft control names.

## Current Architecture
Dual pipelines exist (phrase + pattern). Prefer phrase-based for new features.

## When Adding Code
1. Use PhraseResolver/IntentPipeline
2. Load from data/intents/*.json
3. Validate confidence and required fields
4. Maintain controlId/sequenceId naming alignment
5. Emit debug events for UI

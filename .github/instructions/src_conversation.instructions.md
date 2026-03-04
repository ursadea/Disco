# src/conversation - Intent and Conversation Pipeline

## Purpose
Process user speech/text input into actionable intents for mode execution. Currently has dual architecture - prefer phrase-based pipeline for new code.

## Key Files

### Phrase-Based Pipeline (PREFER)
- `PhraseResolver.h/cpp` - Maps phrases to intents
- `IntentPipeline.h/cpp` - Intent routing and execution
- `IntentResolver.h/cpp` - Intent type resolution

### Pattern-Based System (EXISTS, but prefer phrase pipeline for new features)
- `PatternMatcher.h/cpp` - Regex pattern matching
- `ConversationManager.h/cpp` - Context-aware conversation state

## Intent Types
```cpp
enum class IntentType {
    Control,              // Direct control action
    RunSequence,         // Execute multi-step sequence
    RunChecklist,        // Start interactive checklist
    Query,               // Information request
    ChangeMode,          // Mode switching
    Unknown              // Unrecognized intent
};
```

## Patterns to Follow

### Intent Structure
```cpp
struct Intent {
    IntentType type;
    std::string intent;          // Intent name (e.g., "control_landing_gear")
    std::string controlId;       // For Control type (e.g., "LANDING_GEAR_DOWN")
    std::string sequenceId;      // For RunSequence type
    std::string checklistId;     // For RunChecklist type
    std::string query;           // For Query type
    float confidence;            // 0.0-1.0
    std::map<std::string, std::string> parameters;
};
```

### Phrase-Based Resolution (PREFERRED)
```cpp
class PhraseResolver {
public:
    void LoadPhrases(const std::string& directory);
    Intent ResolvePhrase(const std::string& text) const;
    
private:
    std::vector<PhrasePattern> phrases_;
};

// Usage:
PhraseResolver resolver;
resolver.LoadPhrases("data/intents/");

Intent intent = resolver.ResolvePhrase("lower landing gear");
// Returns: {type: Control, controlId: "LANDING_GEAR_DOWN", confidence: 0.9}
```

### Intent Pipeline Execution
```cpp
class IntentPipeline {
public:
    IntentPipeline(
        ModeController* modeController,
        SequenceRunner* sequenceRunner,
        ChecklistManager* checklistManager,
        DiscoExportInterface* exportInterface
    );
    
    void ProcessText(const std::string& text);
    void ProcessIntent(const Intent& intent);
    
private:
    void RouteToMode(const Intent& intent);
    void ExecuteSequence(const Intent& intent);
    void StartChecklist(const Intent& intent);
};

// Processing flow:
void IntentPipeline::ProcessText(const std::string& text) {
    // 1. Resolve text to intent
    Intent intent = phraseResolver_->ResolvePhrase(text);
    
    // 2. Log for debugging
    DISCO_LOG_DEBUG("Intent: type={}, id={}, confidence={}", 
                    intent.type, intent.intent, intent.confidence);
    
    // 3. Route to appropriate handler
    ProcessIntent(intent);
}

void IntentPipeline::ProcessIntent(const Intent& intent) {
    switch (intent.type) {
        case IntentType::Control:
            RouteToMode(intent);
            break;
            
        case IntentType::RunSequence:
            ExecuteSequence(intent);
            break;
            
        case IntentType::RunChecklist:
            StartChecklist(intent);
            break;
            
        case IntentType::Query:
            HandleQuery(intent);
            break;
            
        default:
            DISCO_LOG_WARN("Unknown intent type");
    }
}
```

## Integration Points

### With Voice Manager
```cpp
// Voice transcripts → intent pipeline
voiceManager_->SetTranscriptCallback([this](const std::string& text) {
    intentPipeline_->ProcessText(text);
});
```

### With Mode Controller
```cpp
// Intent pipeline → mode controller
void IntentPipeline::RouteToMode(const Intent& intent) {
    modeController_->ProcessIntent(intent);
}

// Mode controller → specific mode handler
void ModeController::ProcessIntent(const Intent& intent) {
    if (currentMode_ == Mode::DirectControl) {
        directControlMode_->HandleIntent(intent);
    }
}
```

### With UI (Debug Events)
```cpp
// Intent pipeline emits debug events for UI trace
void IntentPipeline::ProcessIntent(const Intent& intent) {
    // Emit for UI debug panel
    IntentDebugEvent event{
        intent.intent,
        intent.type,
        intent.confidence,
        std::chrono::system_clock::now()
    };
    eventQueue_->push(EventType::IntentProcessed, event);
    
    // Process intent...
}
```

## Intent Data Format (JSON)

### Intent Definition File
```json
{
    "category": "flight_controls",
    "phrases": [
        {
            "pattern": "lower|drop|extend landing gear",
            "intent": "control_landing_gear_down",
            "type": "control",
            "controlId": "LANDING_GEAR_DOWN",
            "confidence": 0.9
        },
        {
            "pattern": "start|run cold start checklist",
            "intent": "checklist_cold_start",
            "type": "checklist",
            "checklistId": "f4e_cold_start",
            "confidence": 0.85
        }
    ]
}
```

### Loading Intent Data
```cpp
void PhraseResolver::LoadPhrases(const std::string& directory) {
    // Load all JSON files from directory
    for (const auto& file : std::filesystem::directory_iterator(directory)) {
        if (file.path().extension() == ".json") {
            LoadPhraseFile(file.path().string());
        }
    }
}

void PhraseResolver::LoadPhraseFile(const std::string& path) {
    std::ifstream file(path);
    nlohmann::json data = nlohmann::json::parse(file);
    
    for (const auto& phrase : data["phrases"]) {
        PhrasePattern pattern{
            phrase["pattern"],
            phrase["intent"],
            phrase["type"],
            phrase.value("controlId", ""),
            phrase.value("sequenceId", ""),
            phrase.value("checklistId", ""),
            phrase.value("confidence", 0.8f)
        };
        phrases_.push_back(pattern);
    }
}
```

## Pattern Matching

### Simple Pattern Matching
```cpp
// Supports pipe-separated alternatives:
"lower|drop|extend landing gear"
// Matches: "lower landing gear", "drop landing gear", "extend landing gear"

"start|begin|run engine start"
// Matches: "start engine start", "begin engine start", "run engine start"
```

### Context-Aware Matching (ConversationManager)
```cpp
class ConversationManager {
public:
    void SetContext(const std::string& key, const std::string& value);
    std::string GetContext(const std::string& key) const;
    void ClearContext();
    
    Intent ResolveWithContext(const std::string& text);
};

// Example - aircraft-specific phrases:
conversationManager.SetContext("aircraft", "F-4E");

// Now "cold start" can resolve to F-4E specific checklist
Intent intent = conversationManager.ResolveWithContext("cold start");
// Returns: checklistId = "f4e_cold_start" (not f14_cold_start)
```

## Common Patterns

### Intent Validation
```cpp
bool IntentPipeline::ValidateIntent(const Intent& intent) const {
    // Check confidence threshold
    if (intent.confidence < 0.5f) {
        DISCO_LOG_WARN("Low confidence intent: {}", intent.confidence);
        return false;
    }
    
    // Validate required fields based on type
    switch (intent.type) {
        case IntentType::Control:
            if (intent.controlId.empty()) {
                DISCO_LOG_ERROR("Control intent missing controlId");
                return false;
            }
            break;
            
        case IntentType::RunSequence:
            if (intent.sequenceId.empty()) {
                DISCO_LOG_ERROR("Sequence intent missing sequenceId");
                return false;
            }
            break;
            
        // ... validate other types
    }
    
    return true;
}
```

### Confidence Handling
```cpp
void IntentPipeline::ProcessIntent(const Intent& intent) {
    if (intent.confidence < 0.5f) {
        // Low confidence - ask for clarification
        voiceManager_->Speak("I'm not sure what you meant. Can you repeat that?");
        return;
    }
    
    if (intent.confidence < 0.7f) {
        // Medium confidence - confirm before executing
        voiceManager_->Speak("Did you say '" + intent.intent + "'?");
        // Wait for confirmation...
    } else {
        // High confidence - execute directly
        RouteIntent(intent);
    }
}
```

## Common Issues

### ❌ Don't: Ignore intent confidence
```cpp
void ProcessIntent(const Intent& intent) {
    // Always executes, even if confidence is 0.1!
    RouteIntent(intent);
}
```

### ✅ Do: Validate confidence and handle low-confidence cases
```cpp
void ProcessIntent(const Intent& intent) {
    if (intent.confidence < 0.5f) {
        HandleLowConfidence(intent);
        return;
    }
    RouteIntent(intent);
}
```

### ❌ Don't: Assume controlId/sequenceId exists
```cpp
// This will fail if controlId is empty:
exportInterface_->SendClick(intent.controlId);
```

### ✅ Do: Validate intent fields before use
```cpp
if (intent.type == IntentType::Control && !intent.controlId.empty()) {
    auto action = commandTable_->GetAction(intent.controlId);
    if (action) {
        exportInterface_->SendClick(action->device, action->code, action->value);
    }
}
```

### ❌ Don't: Use mismatched control IDs between intent and command table
```json
// Intent file:
{"pattern": "landing gear", "controlId": "gear_down"}

// Command table:
{"LANDING_GEAR_DOWN": {...}}  // Doesn't match!
```

### ✅ Do: Use exact same control IDs everywhere
```json
// Both files use:
"LANDING_GEAR_DOWN"
```

## Testing

### Intent Resolution Tests
```cpp
TEST(PhraseResolverTest, ResolvesControlIntent) {
    PhraseResolver resolver;
    resolver.LoadPhrases("test_data/intents/");
    
    Intent intent = resolver.ResolvePhrase("lower landing gear");
    
    EXPECT_EQ(intent.type, IntentType::Control);
    EXPECT_EQ(intent.controlId, "LANDING_GEAR_DOWN");
    EXPECT_GE(intent.confidence, 0.8f);
}

TEST(IntentPipelineTest, RoutesControlToMode) {
    MockModeController mockMode;
    IntentPipeline pipeline(&mockMode, ...);
    
    Intent intent{IntentType::Control, "test", "TEST_CONTROL", "", "", "", 0.9f};
    pipeline.ProcessIntent(intent);
    
    EXPECT_TRUE(mockMode.WasCalledWith(intent));
}
```

## Current Architecture Notes

### Dual Pipeline
Two intent processing paths currently exist:
1. **Phrase-based** (PhraseResolver + IntentPipeline) - PREFER THIS
2. **Pattern-based** (PatternMatcher + ConversationManager) - EXISTS

This provides flexibility but creates some overlap. For new features, use the phrase-based pipeline.

### Intent Flow
```
User Speech
    ↓
Voice Manager (ASR)
    ↓
Transcript Text
    ↓
Intent Pipeline
    ↓
Phrase Resolver
    ↓
Intent Object
    ↓
┌─────────────┬──────────────┬───────────────┐
│   Control   │   Sequence   │   Checklist   │
↓             ↓              ↓
Mode          Sequence       Checklist
Controller    Runner         Manager
    ↓             ↓              ↓
Direct        DCS            UI Update
Control       Commands       + Progress
Mode
    ↓
DCS Commands
```

## When Adding Code Here

1. Use PhraseResolver/IntentPipeline for new features
2. Load intent data from JSON files in data/intents/
3. Validate intent confidence and required fields
4. Maintain controlId/sequenceId/checklistId naming alignment
5. Emit debug events for UI trace
6. Handle low-confidence intents gracefully
7. Add tests for new intent patterns
8. Document intent format in JSON files

## Enhancement Ideas (Not Yet Implemented)

- Multi-turn conversation state
- Parameter extraction from phrases ("set altitude to 5000")
- Intent disambiguation UI
- Learning from corrections
- Context-based intent prioritization

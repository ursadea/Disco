# Subsystem 06: Conversation & Intent Engine

## Overview

The Conversation & Intent Engine is the "brain" of Jester. It interprets recognized speech, determines user intent, manages conversational state, and routes requests to the appropriate mode handlers. This is where most systems fall apart if not structured carefully.

## Core Philosophy

**Deterministic First, Smart Second**

Start with strict pattern matching and explicit rules. Add "intelligence" only where needed and with clear boundaries. This prevents the system from becoming unpredictable.

## Responsibilities

1. **Intent Resolution** - Convert ASR text → structured intent
2. **Conversation State Management** - Track dialogue context
3. **Turn-Taking** - Manage pilot ↔ crew interactions
4. **Disambiguation** - Handle ambiguous commands
5. **Context Awareness** - Use aircraft state, active mode for interpretation
6. **Routing** - Send intents to correct mode handler

## Key Components

### 1. Intent Types

**Base Intent:**
```cpp
struct Intent {
    enum class Type {
        COMMAND,        // Direct aircraft control
        QUERY,          // Information request
        TRAINING,       // Educational question
        CHECKLIST_RESPONSE,  // Response to checklist item
        MODE_SWITCH,    // Change operational mode
        CONFIRMATION,   // "Yes", "Check", "Affirmative"
        NEGATION,       // "No", "Negative"
        CORRECTION,     // "Wait", "Cancel that"
        UNKNOWN         // Could not parse
    };
    
    Type type;
    float confidence;  // 0.0 - 1.0
    std::string raw_text;
    std::chrono::steady_clock::time_point timestamp;
};
```

**Specialized Intents:**
```cpp
struct CommandIntent : public Intent {
    std::string command_name;      // "gear_down", "throttle_increase"
    std::map<std::string, std::string> parameters;  // {"value": "50%"}
    
    CommandIntent() { type = Type::COMMAND; }
};

struct QueryIntent : public Intent {
    enum class QueryType {
        STATE,       // "What's my fuel state?"
        PROCEDURE,   // "How do I start the engines?"
        CAPABILITY,  // "Can I fire AIM-7 in this mode?"
        STATUS       // "Jester, status?"
    };
    
    QueryType query_type;
    std::string subject;  // "fuel", "engines", "aim-7", etc.
    
    QueryIntent() { type = Type::QUERY; }
};

struct TrainingIntent : public Intent {
    std::string topic;      // "radar", "weapon systems", "startup"
    std::string question;   // Full question text
    
    TrainingIntent() { type = Type::TRAINING; }
};

struct ChecklistResponseIntent : public Intent {
    std::string item_id;      // Which checklist item
    bool confirmed;           // True if "check", false if problem
    std::string details;      // Optional: "gear down and locked"
    
    ChecklistResponseIntent() { type = Type::CHECKLIST_RESPONSE; }
};
```

### 2. Pattern Matcher

**Purpose:** Convert text to intent using pattern matching

**Design:**
```cpp
class PatternMatcher {
public:
    struct Pattern {
        std::regex regex;
        Intent::Type intent_type;
        std::function<std::unique_ptr<Intent>(const std::smatch&)> extractor;
        float priority;  // Higher priority patterns checked first
    };
    
    void RegisterPattern(const Pattern& pattern);
    std::unique_ptr<Intent> Match(const std::string& text) const;
    
private:
    std::vector<Pattern> patterns_;
};
```

**Example Patterns:**
```cpp
// Gear commands
Pattern gear_pattern {
    .regex = std::regex(R"(gear\s+(up|down))", std::regex::icase),
    .intent_type = Intent::Type::COMMAND,
    .extractor = [](const std::smatch& match) {
        auto intent = std::make_unique<CommandIntent>();
        intent->command_name = "gear";
        intent->parameters["position"] = match[1].str();
        intent->confidence = 0.95f;
        return intent;
    },
    .priority = 1.0f
};

// Query patterns
Pattern fuel_query {
    .regex = std::regex(R"((what's|what is|check)\s+(my\s+)?fuel)", std::regex::icase),
    .intent_type = Intent::Type::QUERY,
    .extractor = [](const std::smatch& match) {
        auto intent = std::make_unique<QueryIntent>();
        intent->query_type = QueryIntent::QueryType::STATE;
        intent->subject = "fuel";
        intent->confidence = 0.9f;
        return intent;
    },
    .priority = 0.8f
};

// Checklist confirmations
Pattern check_confirm {
    .regex = std::regex(R"(^(check|checked|affirmative|roger|yes)$)", std::regex::icase),
    .intent_type = Intent::Type::CONFIRMATION,
    .extractor = [](const std::smatch& match) {
        auto intent = std::make_unique<Intent>();
        intent->type = Intent::Type::CONFIRMATION;
        intent->confidence = 1.0f;
        return intent;
    },
    .priority = 1.0f
};
```

**Advanced Pattern Matching:**
```cpp
// Handle variations: "raise the gear", "gear up", "put the gear up"
Pattern gear_variations {
    .regex = std::regex(
        R"((raise|lower|put|set|move)\s+(?:the\s+)?gear\s+(up|down))" "|"
        R"(gear\s+(up|down))" "|"
        R"((up|down)\s+gear)",
        std::regex::icase
    ),
    .extractor = [](const std::smatch& match) {
        std::string position;
        
        // Extract position from whichever group matched
        for (size_t i = 1; i < match.size(); ++i) {
            if (match[i].matched && (match[i] == "up" || match[i] == "down")) {
                position = match[i].str();
                break;
            }
        }
        
        auto intent = std::make_unique<CommandIntent>();
        intent->command_name = "gear";
        intent->parameters["position"] = position;
        intent->confidence = 0.9f;
        return intent;
    }
};
```

### 3. Intent Resolver

**Purpose:** Orchestrate pattern matching, context, and disambiguation

**Interface:**
```cpp
class IntentResolver {
public:
    IntentResolver(PatternMatcher& matcher, ConversationContext& context);
    
    std::unique_ptr<Intent> Resolve(const std::string& text);
    
    // Add aircraft-specific patterns
    void LoadPatterns(const std::string& aircraft_module);
    
    // Add mode-specific patterns
    void SetActiveMode(const std::string& mode_name);
    
private:
    PatternMatcher& pattern_matcher_;
    ConversationContext& context_;
    
    std::unique_ptr<Intent> ApplyContext(std::unique_ptr<Intent> intent);
    std::unique_ptr<Intent> DisambiguateIfNeeded(std::unique_ptr<Intent> intent);
};
```

**Context-Aware Resolution:**
```cpp
std::unique_ptr<Intent> IntentResolver::Resolve(const std::string& text) {
    // First pass: pattern matching
    auto intent = pattern_matcher_.Match(text);
    
    if (!intent) {
        LOG_WARNING("No pattern matched for: " + text);
        auto unknown = std::make_unique<Intent>();
        unknown->type = Intent::Type::UNKNOWN;
        unknown->raw_text = text;
        unknown->confidence = 0.0f;
        return unknown;
    }
    
    // Second pass: apply conversational context
    intent = ApplyContext(std::move(intent));
    
    // Third pass: disambiguation if needed
    if (intent->confidence < 0.7f) {
        intent = DisambiguateIfNeeded(std::move(intent));
    }
    
    return intent;
}
```

**Contextual Enhancement:**
```cpp
std::unique_ptr<Intent> IntentResolver::ApplyContext(std::unique_ptr<Intent> intent) {
    // If in checklist mode and user says "check", it's a checklist response
    if (context_.GetActiveMode() == "checklist" && 
        intent->type == Intent::Type::CONFIRMATION) {
        
        auto checklist_intent = std::make_unique<ChecklistResponseIntent>();
        checklist_intent->item_id = context_.GetCurrentChecklistItem();
        checklist_intent->confirmed = true;
        checklist_intent->confidence = 1.0f;
        return checklist_intent;
    }
    
    // If expecting confirmation and user says "yes"
    if (context_.IsAwaitingConfirmation() && 
        intent->type == Intent::Type::CONFIRMATION) {
        
        intent->confidence = 1.0f;  // Boost confidence
    }
    
    return intent;
}
```

### 4. Conversation Context

**Purpose:** Track state of ongoing conversation

**Interface:**
```cpp
class ConversationContext {
public:
    // Mode tracking
    void SetActiveMode(const std::string& mode);
    std::string GetActiveMode() const;
    
    // Turn-taking
    enum class Speaker {
        PILOT,
        CREW,
        NONE
    };
    
    void SetCurrentSpeaker(Speaker speaker);
    Speaker GetCurrentSpeaker() const;
    
    // Awaiting responses
    void SetAwaitingConfirmation(bool waiting, const std::string& for_what = "");
    bool IsAwaitingConfirmation() const;
    std::string GetConfirmationSubject() const;
    
    // Checklist state
    void SetCurrentChecklistItem(const std::string& item_id);
    std::string GetCurrentChecklistItem() const;
    
    // Question context (for multi-turn dialogues)
    void SetPendingQuestion(const std::string& question);
    std::string GetPendingQuestion() const;
    void ClearPendingQuestion();
    
    // History (for debugging, logging)
    void RecordUtterance(Speaker speaker, const std::string& text);
    std::vector<std::pair<Speaker, std::string>> GetRecentHistory(int count = 5) const;
    
    // Reset
    void Clear();
    
private:
    std::string active_mode_;
    Speaker current_speaker_;
    
    bool awaiting_confirmation_;
    std::string confirmation_subject_;
    
    std::string current_checklist_item_;
    std::string pending_question_;
    
    std::deque<std::pair<Speaker, std::string>> history_;
    mutable std::mutex mutex_;
};
```

**Usage Example:**
```cpp
// During checklist execution
context.SetActiveMode("checklist");
context.SetCurrentChecklistItem("landing_gear");
context.SetCurrentSpeaker(ConversationContext::Speaker::CREW);
context.RecordUtterance(Speaker::CREW, "Landing gear?");

// User responds
context.SetCurrentSpeaker(ConversationContext::Speaker::PILOT);
auto intent = resolver.Resolve("check");  // Automatically becomes ChecklistResponseIntent

context.RecordUtterance(Speaker::PILOT, "check");
```

### 5. Conversation Manager

**Purpose:** High-level conversation flow orchestration

**Interface:**
```cpp
class ConversationManager {
public:
    ConversationManager(IntentResolver& resolver, 
                       ConversationContext& context,
                       ModeController& modes,
                       TTSEngine& tts);
    
    // Process incoming ASR result
    void ProcessSpeech(const std::string& text);
    
    // Crew speaks to pilot
    void CrewSays(const std::string& text, bool wait_for_response = false);
    
    // Check if crew is currently speaking
    bool IsCrewSpeaking() const;
    
    // Allow interruptions
    void InterruptCrew();
    
private:
    void HandleIntent(std::unique_ptr<Intent> intent);
    void SynthesizeResponse(const std::string& text);
    
    IntentResolver& resolver_;
    ConversationContext& context_;
    ModeController& modes_;
    TTSEngine& tts_;
    
    std::atomic<bool> crew_speaking_;
};
```

**Processing Flow:**
```cpp
void ConversationManager::ProcessSpeech(const std::string& text) {
    LOG_INFO("Processing speech: " + text);
    
    // Record pilot utterance
    context_.RecordUtterance(ConversationContext::Speaker::PILOT, text);
    
    // Resolve intent
    auto intent = resolver_.Resolve(text);
    
    if (intent->type == Intent::Type::UNKNOWN) {
        LOG_WARNING("Could not understand: " + text);
        CrewSays("Say again?", true);
        return;
    }
    
    // Handle based on intent type
    HandleIntent(std::move(intent));
}

void ConversationManager::HandleIntent(std::unique_ptr<Intent> intent) {
    switch (intent->type) {
        case Intent::Type::COMMAND: {
            auto* cmd = static_cast<CommandIntent*>(intent.get());
            
            // Acknowledge
            CrewSays("Roger, " + cmd->command_name);
            
            // Route to active mode handler
            modes_.GetActiveHandler()->HandleCommand(*cmd);
            break;
        }
        
        case Intent::Type::QUERY: {
            auto* query = static_cast<QueryIntent*>(intent.get());
            
            // Route to mode handler to generate response
            std::string response = modes_.GetActiveHandler()->HandleQuery(*query);
            CrewSays(response);
            break;
        }
        
        case Intent::Type::CONFIRMATION: {
            if (context_.IsAwaitingConfirmation()) {
                // Process confirmation
                modes_.GetActiveHandler()->HandleConfirmation(true);
                context_.SetAwaitingConfirmation(false);
            }
            break;
        }
        
        // ... handle other intent types
    }
}
```

### 6. Turn-Taking Logic

**Purpose:** Manage who's "speaking" and prevent overlap

**Rules:**
1. Only one speaker at a time
2. Crew finishes current utterance before pilot can interrupt (unless urgent)
3. After crew asks question, wait for pilot response
4. Timeout if pilot doesn't respond (remind or continue)

**Implementation:**
```cpp
class TurnManager {
public:
    void CrewStartsSpeaking();
    void CrewFinishesSpeaking();
    bool CanPilotSpeak() const;
    
    void SetAwaitingResponse(bool waiting);
    bool IsAwaitingResponse() const;
    
    // For urgent interruptions ("CANCEL THAT!")
    void ForceInterrupt();
    
private:
    std::atomic<bool> crew_speaking_;
    std::atomic<bool> awaiting_pilot_response_;
    std::chrono::steady_clock::time_point last_crew_speech_;
};

bool TurnManager::CanPilotSpeak() const {
    // Allow pilot to speak if:
    // 1. Crew not speaking, OR
    // 2. Crew waiting for response, OR
    // 3. Urgent interrupt requested
    return !crew_speaking_ || awaiting_pilot_response_;
}
```

## Pattern Definition Files

Patterns should be data-driven where possible:

**patterns/f4e_commands.json:**
```json
{
  "patterns": [
    {
      "regex": "gear\\s+(up|down)",
      "intent_type": "command",
      "command": "gear",
      "param_mapping": {
        "1": "position"
      },
      "confidence": 0.95
    },
    {
      "regex": "(raise|lower)\\s+(?:the\\s+)?gear",
      "intent_type": "command",
      "command": "gear",
      "param_mapping": {
        "1": "action"
      },
      "param_transform": {
        "raise": "up",
        "lower": "down"
      },
      "confidence": 0.9
    },
    {
      "regex": "flaps\\s+(up|down|auto|maneuvering)",
      "intent_type": "command",
      "command": "flaps",
      "param_mapping": {
        "1": "position"
      },
      "confidence": 0.95
    }
  ]
}
```

**Pattern Loader:**
```cpp
class PatternLoader {
public:
    bool LoadFromFile(PatternMatcher& matcher, const std::string& filepath);
    
private:
    Pattern JSONToPattern(const nlohmann::json& json);
};
```

## Disambiguation Strategies

When confidence is low or multiple intents match:

### Strategy 1: Clarification Question

```cpp
std::unique_ptr<Intent> IntentResolver::DisambiguateIfNeeded(std::unique_ptr<Intent> intent) {
    if (intent->confidence < 0.7f) {
        // Ask for clarification
        std::string question = GenerateClarificationQuestion(intent.get());
        context_.SetPendingQuestion(question);
        
        // Queue TTS
        CrewSays(question, true);
        
        // Return partial intent, will be completed on next utterance
        return intent;
    }
    
    return intent;
}

std::string GenerateClarificationQuestion(const Intent* intent) {
    if (intent->type == Intent::Type::COMMAND) {
        auto* cmd = static_cast<const CommandIntent*>(intent);
        return "Did you say " + cmd->command_name + "?";
    }
    
    return "Say again?";
}
```

### Strategy 2: Most Likely + Confirmation

```cpp
// Execute most likely interpretation but ask for confirmation
CrewSays("Roger, setting gear down, is that correct?");
context_.SetAwaitingConfirmation(true, "gear_down");

// If pilot says "negative", undo and ask again
```

## Error Handling

### Low Confidence Speech Recognition

```cpp
void ConversationManager::ProcessSpeech(const std::string& text, float asr_confidence) {
    if (asr_confidence < 0.6f) {
        LOG_WARNING("Low ASR confidence: " + std::to_string(asr_confidence));
        CrewSays("Say again, didn't copy.");
        return;
    }
    
    // Continue with intent resolution...
}
```

### Ambiguous Commands

```cpp
// User says "flaps" without position
// Multiple interpretations possible
if (intent->type == Intent::Type::COMMAND && 
    static_cast<CommandIntent*>(intent.get())->parameters.empty()) {
    
    CrewSays("Flaps to what position?");
    context_.SetPendingQuestion("flaps_position");
    return;
}
```

### Unknown Commands

```cpp
if (intent->type == Intent::Type::UNKNOWN) {
    // Try to be helpful
    std::string suggestion = FindSimilarCommand(intent->raw_text);
    if (!suggestion.empty()) {
        CrewSays("Unknown command. Did you mean " + suggestion + "?");
    } else {
        CrewSays("I don't understand. Try 'help' for available commands.");
    }
}
```

## Implementation Steps

### Step 1: Intent Types & Base Classes (1 day)
- Define intent hierarchy
- Create base Intent class
- Specialized intent classes

### Step 2: Pattern Matcher (2 days)
- Regex-based pattern matching
- Priority sorting
- Extractor functions
- Unit tests with sample patterns

### Step 3: Conversation Context (1 day)
- State tracking
- Mode awareness
- History recording

### Step 4: Intent Resolver (2 days)
- Integrate pattern matcher
- Context-aware resolution
- Confidence scoring
- Disambiguation logic

### Step 5: Pattern Definitions (2 days)
- JSON schema for patterns
- Pattern loader
- F-4E command patterns (20-30 commands)
- Common patterns (confirmations, negations)

### Step 6: Conversation Manager (2 days)
- Speech processing flow
- Intent routing
- Turn-taking
- Integration with TTS

### Step 7: Testing & Refinement (2 days)
- Unit tests for all components
- Integration tests with mock ASR
- Pattern coverage testing
- Edge case handling

## Testing Strategy

### Unit Tests

```cpp
TEST(PatternMatcher, GearUpCommand) {
    PatternMatcher matcher;
    // Register gear pattern...
    
    auto intent = matcher.Match("gear up");
    ASSERT_NE(intent, nullptr);
    ASSERT_EQ(intent->type, Intent::Type::COMMAND);
    
    auto* cmd = static_cast<CommandIntent*>(intent.get());
    EXPECT_EQ(cmd->command_name, "gear");
    EXPECT_EQ(cmd->parameters["position"], "up");
}

TEST(IntentResolver, ChecklistResponse) {
    ConversationContext context;
    context.SetActiveMode("checklist");
    context.SetCurrentChecklistItem("gear_item");
    
    PatternMatcher matcher;
    IntentResolver resolver(matcher, context);
    
    auto intent = resolver.Resolve("check");
    ASSERT_EQ(intent->type, Intent::Type::CHECKLIST_RESPONSE);
    
    auto* response = static_cast<ChecklistResponseIntent*>(intent.get());
    EXPECT_EQ(response->item_id, "gear_item");
    EXPECT_TRUE(response->confirmed);
}
```

### Integration Tests

```cpp
TEST(ConversationManager, CommandAcknowledgment) {
    // Setup mocks
    MockTTSEngine tts;
    MockModeController modes;
    
    ConversationManager manager(resolver, context, modes, tts);
    
    // Simulate pilot speech
    manager.ProcessSpeech("gear down");
    
    // Verify acknowledgment was synthesized
    EXPECT_TRUE(tts.WasCalled("Roger, gear"));
    
    // Verify command was routed
    EXPECT_TRUE(modes.ReceivedCommand("gear_down"));
}
```

## Dependencies

- **std::regex** - Pattern matching (C++ standard library)
- **nlohmann/json** - Pattern definition files
- Integration with: ASR (input), TTS (output), Mode Controller (routing)

## Deliverables

1. ✅ Intent type definitions
2. ✅ PatternMatcher class
3. ✅ IntentResolver class
4. ✅ ConversationContext class
5. ✅ ConversationManager class
6. ✅ Pattern definition JSON schema
7. ✅ F-4E command patterns (30+ commands)
8. ✅ Turn-taking logic
9. ✅ Disambiguation strategies
10. ✅ Comprehensive unit tests

## Success Criteria

- Can parse 90%+ of common commands correctly
- Handles ambiguity gracefully (asks for clarification)
- Context awareness works (checklist mode vs. direct control)
- Turn-taking prevents overlap
- All unit tests pass
- Integration tests with mock ASR/TTS pass

## Known Challenges

### Challenge: Natural Language Variability
**Solution:** Start with strict patterns, expand based on user feedback

### Challenge: Accent/Speech Recognition Errors
**Solution:** Fuzzy matching, multiple pattern variants, low-confidence handling

### Challenge: Context Switching
**Solution:** Clear state management, explicit mode transitions

## Next Steps

After conversation engine is complete:
1. Integrate with Mode Controllers (they consume intents)
2. Connect to ASR output and TTS input
3. Build pattern libraries for each aircraft module
4. User testing and pattern refinement

---

**Estimated Time:** 10-12 days  
**Priority:** Critical (the "brain" of the system)

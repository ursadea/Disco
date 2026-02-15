# 05: Intent Recognition and Conversation System
## Understanding User Commands

**Document:** 05 of 09  
**Phase:** 2 (Weeks 4-5)  
**Estimated Time:** 2 weeks  
**Prerequisites:** Phase 1 complete (JVE working)

---

## 🎯 Goals

- ✅ Implement pattern-based intent recognition
- ✅ Support natural language variations
- ✅ Create conversation state machine
- ✅ Handle confirmations and corrections
- ✅ Build intent-to-action pipeline

---

## 📋 Key Concepts

### Intent Types

```cpp
enum class IntentType {
    UNKNOWN,
    
    // Direct control
    DIRECT_COMMAND,      // "Gear down"
    
    // Semi-automation
    PROCEDURE_REQUEST,   // "Rig for landing"
    
    // Information
    INFORMATION_QUERY,   // "What's our altitude?"
    
    // Educational
    HELP_REQUEST,        // "How do I start engines?"
    
    // Crew commands
    CREW_TASK_REQUEST,   // "Jester, set up radar"
    
    // Dialog
    CONFIRMATION,        // "Yes" / "Check"
    NEGATION,           // "No" / "Negative"
    CORRECTION          // "No, I meant..."
};
```

### Pattern Matching

```json
{
  "intent": "GEAR_DOWN",
  "patterns": [
    "gear down",
    "lower (?:the )?gear",
    "put (?:the )?gear down",
    "landing gear down",
    "drop (?:the )?gear"
  ],
  "parameters": {
    "control": "GEAR",
    "position": "DOWN"
  }
}
```

---

## 🚀 Implementation

### Step 1: Pattern Matcher

**File: `include/jester/conversation/pattern_matcher.h`**

```cpp
#pragma once

#include <string>
#include <vector>
#include <regex>
#include <memory>

namespace Jester {

struct Pattern {
    std::string id;
    std::regex regex;
    float confidence;
    std::map<std::string, std::string> parameters;
};

class PatternMatcher {
public:
    PatternMatcher();
    
    void AddPattern(const std::string& id, 
                   const std::string& pattern,
                   const std::map<std::string, std::string>& params);
    
    struct Match {
        std::string patternId;
        float confidence;
        std::map<std::string, std::string> parameters;
        std::vector<std::string> captures;
    };
    
    std::vector<Match> MatchText(const std::string& text);
    
private:
    std::vector<Pattern> patterns_;
    float FuzzyMatch(const std::string& text, const std::string& pattern);
};

} // namespace Jester
```

---

### Step 2: Intent Resolver

**File: `include/jester/conversation/intent_resolver.h`**

```cpp
#pragma once

#include "pattern_matcher.h"
#include <functional>

namespace Jester {

struct Intent {
    IntentType type;
    std::string command;
    std::map<std::string, std::string> parameters;
    float confidence;
    std::string sourceText;
};

class IntentResolver {
public:
    IntentResolver();
    
    bool LoadPatterns(const std::string& configPath);
    
    Intent Resolve(const std::string& text);
    Intent ResolveWithContext(const std::string& text, 
                             const Intent& previousIntent);
    
private:
    std::unique_ptr<PatternMatcher> matcher_;
    std::map<std::string, IntentType> patternToIntent_;
    
    Intent CreateIntent(const PatternMatcher::Match& match);
};

} // namespace Jester
```

---

### Step 3: Conversation Manager

**File: `include/jester/conversation/conversation_manager.h`**

```cpp
#pragma once

#include "intent_resolver.h"
#include <queue>
#include <functional>

namespace Jester {

enum class ConversationState {
    IDLE,
    AWAITING_CONFIRMATION,
    AWAITING_CLARIFICATION,
    EXECUTING_COMMAND,
    PROVIDING_HELP
};

class ConversationManager {
public:
    using ResponseCallback = std::function<void(const std::string&)>;
    using ActionCallback = std::function<void(const Intent&)>;
    
    ConversationManager();
    
    void SetResponseCallback(ResponseCallback callback);
    void SetActionCallback(ActionCallback callback);
    
    void ProcessSpeech(const std::string& text);
    void Reset();
    
private:
    ConversationState state_;
    Intent pendingIntent_;
    Intent lastIntent_;
    
    std::unique_ptr<IntentResolver> resolver_;
    
    ResponseCallback responseCallback_;
    ActionCallback actionCallback_;
    
    void HandleIntent(const Intent& intent);
    void RequestConfirmation(const Intent& intent);
    void ExecuteIntent(const Intent& intent);
    
    std::string GenerateResponse(const Intent& intent);
    std::vector<std::string> responseVariations_;
};

} // namespace Jester
```

---

## 📝 Pattern Configuration

**File: `data/patterns/f4e_commands.json`**

```json
{
  "aircraft": "F-4E",
  "patterns": [
    {
      "intent": "GEAR_DOWN",
      "patterns": [
        "gear down",
        "lower (?:the )?gear",
        "landing gear down"
      ],
      "parameters": {
        "control": "GEAR",
        "position": "DOWN"
      },
      "responses": [
        "Roger, gear down",
        "Gear down, three green",
        "Lowering gear"
      ]
    },
    {
      "intent": "GEAR_UP",
      "patterns": [
        "gear up",
        "raise (?:the )?gear",
        "retract (?:the )?gear"
      ],
      "parameters": {
        "control": "GEAR",
        "position": "UP"
      },
      "responses": [
        "Roger, gear up",
        "Gear up and locked"
      ]
    },
    {
      "intent": "MASTER_ARM_ON",
      "patterns": [
        "master arm on",
        "arm (?:the )?weapons?",
        "weapons? hot"
      ],
      "parameters": {
        "control": "MASTER_ARM",
        "position": "ON"
      },
      "responses": [
        "Roger, master arm on",
        "Weapons armed",
        "Master arm hot"
      ]
    }
  ]
}
```

---

## 🧪 Testing

### Unit Tests

```cpp
// Test pattern matching
TEST(PatternMatcher, BasicMatch) {
    PatternMatcher matcher;
    matcher.AddPattern("gear_down", "gear down", {});
    
    auto matches = matcher.MatchText("gear down");
    ASSERT_EQ(matches.size(), 1);
    EXPECT_EQ(matches[0].patternId, "gear_down");
}

// Test intent resolution
TEST(IntentResolver, GearDownVariations) {
    IntentResolver resolver;
    resolver.LoadPatterns("patterns/f4e_commands.json");
    
    std::vector<std::string> variations = {
        "gear down",
        "lower the gear",
        "put the gear down",
        "landing gear down"
    };
    
    for (const auto& text : variations) {
        auto intent = resolver.Resolve(text);
        EXPECT_EQ(intent.type, IntentType::DIRECT_COMMAND);
        EXPECT_EQ(intent.command, "GEAR_DOWN");
    }
}
```

---

## ✅ Validation

- [ ] Pattern matcher recognizes basic commands
- [ ] Intent resolver handles variations
- [ ] Conversation manager maintains state
- [ ] Confirmations work correctly
- [ ] Response generation natural

---

**Next:** [06_Mode_Implementations.md](./06_Mode_Implementations.md)

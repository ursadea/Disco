# Jester AI Integration & Conflict Resolution

## The Problem

Heatblur's F-4E and F-14 include sophisticated AI crew members (WSO "Jester" in F-4E, RIO "Jester" in F-14) that:
- Execute complex tasks autonomously
- Provide critical system management
- Make tactical decisions
- Handle emergency procedures
- Interact with aircraft systems in ways we can't fully replicate

**Simply silencing the real Jester and replacing him entirely could be dangerous.**

## Safety-Critical Functions We Cannot Replace

### F-14 RIO (Jester) Functions

**Radar Management:**
- TWS (Track While Scan) track management
- Automatic target prioritization
- Threat assessment and warnings
- Lock maintenance during maneuvering
- IFF interrogation

**Weapons Employment:**
- Phoenix employment zone calculations
- Sparrow/Sidewinder solution computation
- Ripple fire management
- Weapon status monitoring

**Navigation & Systems:**
- TACAN management
- INS alignment monitoring
- Datalink management
- ECM threat warnings
- Emergency procedures (fire, hydraulic failure, etc.)

**Tactical Decisions:**
- "Bandit! 2 o'clock, 15 miles!"
- "Spike! SAM at 9 o'clock!"
- "Judy" calls (RIO has the intercept)
- "Fuel state critical" warnings

### F-4E WSO (Jester) Functions

**Weapons Systems:**
- Radar bombing calculations
- WRCS (Weapons Release Computer Set) management
- AGM-65 Maverick employment
- Walleye guidance
- Dive bombing computer settings

**Navigation:**
- INS waypoint management
- TACAN updates
- Ground mapping radar interpretation

**Defensive Systems:**
- RWR (Radar Warning Receiver) interpretation
- Chaff/flare programs
- ECM pod management

**Emergency Systems:**
- Ejection seat arming
- Fire warnings
- System failure advisories

## Mode-by-Mode Safety Analysis

### Mode 1: Direct Control

**User Request:** "Gear down", "Flaps up", "Master arm on"

**Conflict Risk:** ⚠️ **LOW-MEDIUM**

**Analysis:**
- These are simple switch commands
- Real Jester doesn't usually touch these
- Exception: Emergency situations (gear won't extend, hydraulic failure)

**Safe Approach:**
```
Priority: Real Jester > Our Jester

IF real Jester is speaking/acting on critical emergency:
    → Suppress our voice commands
    → Let real Jester handle it
    → Log: "Deferred to AI: emergency in progress"

ELSE:
    → Execute our command
    → Real Jester continues background monitoring
```

**Implementation:**
```cpp
bool DirectControlMode::HandleCommand(const CommandIntent& cmd) {
    // Check if real Jester is currently handling emergency
    if (aircraft_state.IsEmergencyActive()) {
        LOG_WARNING("Emergency in progress, deferring to AI crew");
        tts_manager.Speak("You've got it", /* low priority */);
        return false;
    }
    
    // Safe to execute
    return ExecuteCommand(cmd);
}
```

### Mode 2: Sequence Execution

**User Request:** "Start engines", "Run radar startup"

**Conflict Risk:** ⚠️⚠️ **MEDIUM-HIGH**

**Analysis:**
- Sequences involve timed, multi-step procedures
- Real Jester may be executing parallel tasks
- Could conflict with AI's own startup logic
- Risk of double-commands or out-of-sequence steps

**Unsafe Scenario:**
```
User: "Start engines"
Our Jester: Begins engine start sequence
Real Jester: "Fire warning, left engine!" (during start)
Our Jester: Continues sequence (BAD!)
```

**Safe Approach:**
```
Option A: Pause on AI Interruption

WHILE sequence executing:
    IF real Jester speaks critical warning:
        → PAUSE sequence immediately
        → Yield control to AI
        → Await user confirmation to resume
        
Option B: Emergency Override

During sequence:
    Monitor aircraft state for:
        - Fire warnings
        - Hydraulic failures
        - Electrical failures
        
    IF emergency detected:
        → ABORT sequence
        → Announce: "Aborting sequence, emergency detected"
        → Let AI handle
```

**Implementation:**
```cpp
class SequenceExecutor {
public:
    void ExecuteStep(const SequenceStep& step) {
        // Check for emergencies before each step
        if (emergency_monitor.IsEmergencyActive()) {
            PauseSequence();
            tts_manager.Speak("Pausing sequence, handling emergency");
            
            // Publish event for user awareness
            Event evt;
            evt.type = EventType::SEQUENCE_PAUSED_EMERGENCY;
            event_bus.Publish(evt);
            return;
        }
        
        // Safe to proceed
        step.Execute();
    }
};
```

### Mode 3: Checklist Mode

**User Request:** Run pre-flight checklist

**Conflict Risk:** ⚠️ **LOW**

**Analysis:**
- Checklists are pilot-paced
- Real Jester doesn't interrupt checklists
- Challenge-response is safe
- Exception: If emergency occurs during checklist

**Safe Approach:**
```
Normal Operation:
    Our Jester: "Canopy?"
    Pilot: "Closed and locked"
    Our Jester: "Check"
    
Emergency During Checklist:
    Our Jester: "Oxygen?"
    Real Jester: "FIRE WARNING, RIGHT ENGINE!"
    Our Jester: → Immediately stop checklist
                → "Emergency detected, checklist suspended"
    Real Jester: → Takes over
```

**Implementation:**
```cpp
class ChecklistMode {
    void OnCrewResponse(const std::string& response) {
        if (emergency_monitor.IsEmergencyActive()) {
            SuspendChecklist();
            tts_manager.Speak("Checklist suspended, emergency in progress", 
                            /* high priority */);
            return;
        }
        
        // Normal checklist flow
        ProcessChecklistResponse(response);
    }
};
```

### Mode 4: Crew Command Mode

**User Request:** "Jester, set up radar for air-to-air"

**Conflict Risk:** ⚠️⚠️⚠️ **HIGH - MOST DANGEROUS**

**Analysis:**
- **This is the most problematic mode**
- Real Jester is already managing these systems autonomously
- We're asking our voice system to do what real Jester is designed to do
- High risk of:
  - Conflicting radar mode changes
  - Fighting over TWS/RWS/STT modes
  - Interfering with AI's tactical decisions
  - Missing critical threats while our system "works on it"

**Unsafe Scenario:**
```
User: "Jester, set up radar for air-to-air"
Our Jester: Begins radar configuration
Real Jester: Detects threat, switches to STT automatically
Our Jester: Switches back to TWS (following our command)
Real Jester: "Lost lock!" 
Result: Chaos
```

**Critical Issue:**
Real Jester's strength is **autonomous tactical management**. Mode 4 undermines this.

**Safe Approaches:**

**Option A: Hybrid Mode - Our Jester = Interface, Real Jester = Worker**
```
User: "Jester, set up radar for air-to-air"
Our Jester: "Roger" (voice acknowledgment only)
            → Sends command to DCS-BIOS
            → Real Jester receives command via DCS
            → Real Jester executes with his AI logic
Our Jester: Monitors and announces completion
            → "Radar configured for air-to-air"
```

**Option B: Advisory Mode - Don't Touch, Just Inform**
```
User: "Jester, how's the radar setup?"
Our Jester: → Queries DCS-BIOS for radar state
            → "Radar is in TWS, tracking 4 targets"
            
User: "Jester, switch to boresight"
Our Jester: → Actually executes the mode change
            → Real Jester's AI adapts
```

**Option C: Supervised Automation**
```
User: "Jester, set up radar for air-to-air"
Our Jester: → Checks what Real Jester is currently doing
            
IF Real Jester is actively tracking threats:
    Our Jester: "Negative, I've got threats tracked"
ELSE:
    Our Jester: Executes configuration
    Real Jester: Monitors and can override
```

**Recommended Implementation:**
```cpp
class CrewCommandMode {
public:
    void HandleCommand(const CommandIntent& cmd) {
        if (cmd.command_name == "setup_radar_aa") {
            // Check current tactical situation
            auto threat_count = aircraft_state.GetTrackedThreats();
            auto ai_busy = aircraft_state.IsAIExecutingTask();
            
            if (threat_count > 0 || ai_busy) {
                // Don't interfere with Real Jester's work
                tts_manager.Speak("Negative, I'm working threats");
                LOG_INFO("Crew command blocked: AI actively engaged");
                return;
            }
            
            // Safe to execute
            ExecuteRadarSetup();
            
            // Monitor for AI override
            RegisterAIOverrideCallback([this]() {
                tts_manager.Speak("Adjusting for threat");
            });
        }
    }
};
```

### Mode 5: Training Mode

**User Request:** "Jester, how do I start the engines?"

**Conflict Risk:** ✅ **NONE**

**Analysis:**
- Pure information query
- No aircraft interaction
- Real Jester unaffected
- Completely safe

**Implementation:**
```cpp
class TrainingMode {
    void HandleQuery(const QueryIntent& query) {
        // Just provide information, no aircraft control
        std::string response = knowledge_base.Query(query.subject);
        tts_manager.Speak(response);
    }
};
```

## Recommended Architecture: Cooperative Control

### The Solution: Hierarchical Priority System

```
Priority Levels:
1. Real Jester (Emergency)     ← Highest, cannot be overridden
2. Real Jester (Tactical)      ← High, can request we stand down
3. Our Jester (User Command)   ← Medium, unless emergency
4. Real Jester (Routine)       ← Low, can be suppressed
5. Our Jester (Advisory)       ← Lowest
```

### Implementation: Aircraft State Monitor

**New Component: AI Crew Monitor**

```cpp
class AICrewMonitor {
public:
    enum class AIActivityLevel {
        IDLE,              // AI not doing anything critical
        ROUTINE,           // Normal background tasks
        TACTICAL,          // Actively managing threats/weapons
        EMERGENCY          // Handling emergency situation
    };
    
    AIActivityLevel GetCurrentActivity() const;
    bool IsAISpeaking() const;
    bool IsAIExecutingCriticalTask() const;
    
    // Subscribe to AI state changes
    void OnAIActivityChange(std::function<void(AIActivityLevel)> callback);
    
private:
    void MonitorDCSBIOSForAIState();
    void DetectEmergencies();
    void DetectTacticalActivity();
};
```

**How to detect AI activity:**

```cpp
AIActivityLevel AICrewMonitor::GetCurrentActivity() const {
    // Check for emergencies
    if (aircraft_state.GetValue(ADDR_FIRE_WARNING) != 0 ||
        aircraft_state.GetValue(ADDR_HYDRAULIC_FAILURE) != 0) {
        return AIActivityLevel::EMERGENCY;
    }
    
    // Check for tactical activity (F-14 specific)
    auto radar_mode = aircraft_state.GetValue(ADDR_RADAR_MODE);
    auto tracked_targets = aircraft_state.GetValue(ADDR_TRACKED_TARGETS);
    
    if (radar_mode == RADAR_MODE_STT || tracked_targets > 0) {
        return AIActivityLevel::TACTICAL;
    }
    
    // Check for AI voice activity (harder to detect)
    // May need to use sound volume threshold or specific DCS state
    
    return AIActivityLevel::IDLE;
}
```

### Integration with Conversation Manager

```cpp
class ConversationManager {
public:
    void ProcessSpeech(const std::string& text) {
        auto ai_activity = ai_monitor.GetCurrentActivity();
        
        // Emergency - always defer
        if (ai_activity == AIActivityLevel::EMERGENCY) {
            LOG_WARNING("AI handling emergency, suppressing command");
            tts_manager.Speak("You've got it", /* low priority, brief */);
            return;
        }
        
        // Tactical - ask before interfering
        if (ai_activity == AIActivityLevel::TACTICAL) {
            auto intent = resolver.Resolve(text);
            
            if (WouldInterruptAI(intent)) {
                LOG_INFO("Would interrupt AI tactical work, seeking confirmation");
                context.SetAwaitingConfirmation(true, "interrupt_ai");
                tts_manager.Speak("I'm working threats, confirm override?");
                return;
            }
        }
        
        // Normal processing
        ProcessIntent(resolver.Resolve(text));
    }
    
private:
    bool WouldInterruptAI(const Intent* intent) {
        if (intent->type == Intent::Type::COMMAND) {
            auto* cmd = static_cast<const CommandIntent*>(intent);
            
            // Commands that would interfere with AI
            std::set<std::string> tactical_commands = {
                "radar_mode", "weapon_select", "lock_target", "break_lock"
            };
            
            return tactical_commands.count(cmd->command_name) > 0;
        }
        
        return false;
    }
    
    AICrewMonitor ai_monitor;
};
```

## Real Jester Voice Management

### Option 1: Reduce Real Jester Volume (Safest)

**DCS Settings:**
```lua
-- In DCS settings or mission editor
options.audio.cockpit_voice_level = 0.2  -- 20% volume for real Jester
```

**Advantages:**
- Real Jester still speaks (critical warnings heard)
- Our Jester is louder (primary voice)
- User hears both when needed

**Disadvantages:**
- Two voices can be confusing
- Not fully immersive

### Option 2: Selective Audio Filtering (Complex)

**Monitor and classify Real Jester audio:**

```cpp
class JesterAudioFilter {
public:
    enum class JesterCallType {
        EMERGENCY,      // "FIRE WARNING!"
        TACTICAL,       // "Bandit, 2 o'clock!"
        ROUTINE,        // "Roger"
        ACKNOWLEDGMENT  // "Check"
    };
    
    bool ShouldAllowRealJesterAudio(JesterCallType type) {
        switch (type) {
            case JesterCallType::EMERGENCY:
                return true;  // Always allow
                
            case JesterCallType::TACTICAL:
                return !our_jester_speaking;  // Allow if we're quiet
                
            case JesterCallType::ROUTINE:
            case JesterCallType::ACKNOWLEDGMENT:
                return false;  // Suppress, we'll handle
        }
    }
};
```

**Implementation Note:** This requires audio interception which may not be possible without DCS modification.

### Option 3: DCS Modification (Not Feasible)

Would require Heatblur to add:
- API to disable specific Jester voice lines
- Granular control over AI voice
- Likely not available

### Recommended: Option 1 (Reduced Volume)

Set Real Jester to low volume, document it clearly for users:

**In User Manual:**
```markdown
## Real Jester Integration

Jester Voice Control works alongside Heatblur's AI crew member:

1. Open DCS Settings → Audio
2. Set "Cockpit Voice Volume" to 20%
3. Set "Effects Volume" to 100%

This allows:
- Your voice-controlled Jester speaks normally
- Real Jester's emergency warnings still audible
- Best of both worlds

⚠️ **IMPORTANT**: Real Jester still manages critical systems.
Do not disable him completely - he provides essential safety features.
```

## Configuration Options

**config.json:**

```json
{
  "ai_integration": {
    "respect_ai_priority": true,
    "defer_to_ai_in_emergency": true,
    "defer_to_ai_in_combat": true,
    "allow_ai_override": true,
    "ai_activity_check_interval_ms": 100,
    
    "emergency_keywords": [
      "FIRE", "WARNING", "CAUTION", "HYDRAULIC", 
      "EMERGENCY", "EJECT"
    ],
    
    "tactical_keywords": [
      "BANDIT", "SPIKE", "SAM", "MISSILE", "JUDY"
    ]
  }
}
```

## Summary: Safety-First Approach

### Core Principle

**Our Jester = Voice Interface**  
**Real Jester = Safety & Tactical AI**

### Safe Modes

✅ **Mode 1 (Direct Control)** - Safe with emergency checks  
✅ **Mode 3 (Checklist)** - Safe, can suspend on emergency  
✅ **Mode 5 (Training)** - Completely safe, no aircraft control

### Risky Modes (Need Special Handling)

⚠️ **Mode 2 (Sequences)** - Need emergency pause/abort  
⚠️⚠️ **Mode 4 (Crew Commands)** - Need AI activity monitoring

### Implementation Priority

1. **Add AI Crew Monitor subsystem** (new subsystem)
2. **Implement emergency detection** (DCS-BIOS state monitoring)
3. **Add priority/override logic** (to ConversationManager)
4. **Test thoroughly** in emergency scenarios
5. **Document limitations** clearly for users

### Acceptance Criteria

- ✅ Real Jester can always interrupt for emergencies
- ✅ Our system defers to Real Jester in combat
- ✅ User can override if they confirm
- ✅ Emergency warnings never suppressed
- ✅ No commands execute during emergencies

## Recommendation for Requirements Update

**Add to JesterRequirements document:**

```markdown
### 8. AI Crew Integration (NEW)

The system shall integrate cooperatively with Heatblur's AI crew:

FR-8.1: The system shall monitor AI crew activity state
FR-8.2: The system shall defer to AI crew during emergencies
FR-8.3: The system shall avoid interfering with AI tactical operations
FR-8.4: Emergency warnings from AI crew shall never be suppressed
FR-8.5: The system shall provide user override with confirmation
FR-8.6: AI crew activity shall be displayed in UI
```

---

**This is a critical safety issue that needs to be in Phase 0 or Phase 1!**


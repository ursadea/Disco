# AI Crew Monitor - Quick Start

## Overview

The AI Crew Monitor subsystem prevents conflicts between our voice system and Heatblur's AI crew members ("Jester" in F-4E/F-14). It monitors AI activity and enforces a hierarchical priority system to ensure safety.

## The Problem

Heatblur's F-4E and F-14 include sophisticated AI crew members that:
- Handle emergency procedures autonomously
- Make tactical decisions (radar, weapons)
- Provide critical warnings
- Manage complex systems

**Simply replacing Real Jester could be dangerous!**

## Priority System

```
1. Real Jester (Emergency)     ← Highest - NEVER interrupt
2. Real Jester (Tactical)      ← High - Be careful
3. Our Jester (User Command)   ← Medium - Normal operation
4. Real Jester (Routine)       ← Low - Can be suppressed
5. Our Jester (Advisory)       ← Lowest - Just information
```

## Activity Levels

### EMERGENCY (Level 4)
**When**: Fire warnings, hydraulic failures, system malfunctions  
**Behavior**: **ALL commands blocked**, Real Jester has full control  
**Example**: "FIRE WARNING, RIGHT ENGINE!"

### TACTICAL (Level 3)
**When**: Radar locked, tracking threats, weapons armed  
**Behavior**: Complex commands blocked, simple commands allowed  
**Example**: Tracking bandits, locked on target

### ROUTINE (Level 2)
**When**: Normal operations, background monitoring  
**Behavior**: All commands allowed  
**Example**: Flying normally, systems nominal

### IDLE (Level 1)
**When**: AI not active  
**Behavior**: All commands allowed  
**Example**: On ground, systems off

## Quick Start

### Basic Usage

```cpp
#include "ai_monitor/ai_crew_monitor.h"

// Create components
DCSManager dcs_manager(config, event_bus);
AICrewMonitor ai_monitor(dcs_manager, config, event_bus);

// Initialize
ai_monitor.Initialize();

// Check AI activity before executing command
if (ai_monitor.CanExecuteCommand("gear_down")) {
    ExecuteCommand();
} else {
    // AI is busy - defer or ask user
    std::cout << "AI crew is busy, defer to Jester\n";
}
```

### Subscribe to Activity Changes

```cpp
event_bus.Subscribe(EventType::AI_ACTIVITY_CHANGED, [](const Event& e) {
    const auto& state = std::any_cast<AIActivityState>(e.data);
    
    if (state.IsEmergency()) {
        // Emergency! Stop everything
        std::cout << "Emergency detected!\n";
    }
    else if (state.IsTactical()) {
        // Tactical engagement
        std::cout << "Jester is working threats\n";
    }
});
```

### Query Current State

```cpp
auto state = ai_monitor.GetCurrentActivity();

std::cout << "AI Level: " << ActivityLevelToString(state.level) << "\n";
std::cout << "Can Interrupt: " << (state.CanInterrupt() ? "Yes" : "No") << "\n";
std::cout << "Emergency: " << (state.IsEmergency() ? "YES" : "No") << "\n";
```

## Running the Demo

```bash
# Build
cmake --build build

# Run AI Monitor demo
./build/bin/ai_monitor_demo
```

### Demo Features

1. **View AI Activity** - Current state display
2. **Test Command Safety** - Check if commands are safe
3. **Simulate Emergency** - See emergency blocking
4. **Simulate Tactical** - See tactical filtering
5. **Toggle AI Priority** - Enable/disable safety
6. **Real-Time Monitor** - Live activity monitoring

## Command Safety Checking

### Safe Commands (Always Allowed)

```cpp
std::vector<std::string> safe_commands = {
    "gear_down", "gear_up",
    "flaps_down", "flaps_up", 
    "lights_on", "lights_off",
    "canopy_open", "canopy_close"
};
```

### Complex Commands (Blocked During Tactical/Emergency)

```cpp
std::vector<std::string> complex_commands = {
    "radar_mode",
    "weapon_select",
    "lock_target",
    "break_lock",
    "launch_weapon"
};
```

## Configuration

Set in `ConfigManager`:

```cpp
config.Set("ai_integration.respect_ai_priority", true);
config.Set("ai_integration.defer_to_ai_in_emergency", true);
config.Set("ai_integration.defer_to_ai_in_combat", true);
config.Set("ai_integration.ai_activity_check_interval_ms", 100);
```

## Integration with Conversation Manager

```cpp
class ConversationManager {
    void ProcessCommand(const CommandIntent& cmd) {
        // Check AI activity first
        if (!ai_monitor.CanExecuteCommand(cmd.command_name)) {
            auto state = ai_monitor.GetCurrentActivity();
            
            if (state.IsEmergency()) {
                tts_manager.Speak("You've got it");
                return;  // Defer to AI
            }
            
            if (state.IsTactical()) {
                tts_manager.Speak("I'm working threats, confirm override?");
                context.SetAwaitingConfirmation(true);
                return;
            }
        }
        
        // Safe to execute
        ExecuteCommand(cmd);
    }
    
    AICrewMonitor& ai_monitor;
};
```

## Mode-Specific Behavior

### Mode 1: Direct Control
✅ **Safe** - Simple commands, emergency checks

```cpp
if (ai_monitor.IsEmergencyActive()) {
    tts_manager.Speak("Emergency in progress, you've got it");
    return false;  // Block command
}
// Execute command
```

### Mode 2: Sequence Execution
⚠️ **Medium Risk** - Need emergency pause

```cpp
void ExecuteSequence() {
    for (auto& step : sequence) {
        if (ai_monitor.IsEmergencyActive()) {
            PauseSequence();
            tts_manager.Speak("Pausing sequence, emergency");
            return;
        }
        ExecuteStep(step);
    }
}
```

### Mode 3: Checklist Mode
✅ **Safe** - Can suspend on emergency

```cpp
void ProcessChecklistItem() {
    if (ai_monitor.IsEmergencyActive()) {
        SuspendChecklist();
        tts_manager.Speak("Checklist suspended");
        return;
    }
    // Continue checklist
}
```

### Mode 4: Crew Command Mode
⚠️⚠️ **High Risk** - Most dangerous, needs careful handling

```cpp
void HandleCrewCommand() {
    if (ai_monitor.IsTacticallyEngaged()) {
        tts_manager.Speak("Negative, I'm working threats");
        return;  // Don't interfere with AI's work
    }
    // Execute with AI monitoring
}
```

### Mode 5: Training Mode
✅ **Completely Safe** - No aircraft control

```cpp
// Just information, no AI conflict possible
```

## Safety Checks

### Before Executing Any Command

```cpp
bool SafeToExecute(const std::string& command) {
    // 1. Check emergency
    if (ai_monitor.IsEmergencyActive()) {
        LOG_WARNING("Emergency active, blocking command");
        return false;
    }
    
    // 2. Check tactical engagement
    if (ai_monitor.IsTacticallyEngaged()) {
        if (IsComplexCommand(command)) {
            LOG_WARNING("Tactical engagement, blocking complex command");
            return false;
        }
    }
    
    // 3. Use AI monitor's built-in check
    return ai_monitor.CanExecuteCommand(command);
}
```

## Future: DCS-BIOS Integration

Currently in mock mode. Future implementation will detect from DCS:

```cpp
bool DetectEmergency() const {
    // Check DCS-BIOS for emergency states
    if (dcs_manager.GetValue(ADDR_FIRE_WARNING) != 0) return true;
    if (dcs_manager.GetValue(ADDR_HYDRAULIC_FAILURE) != 0) return true;
    if (dcs_manager.GetValue(ADDR_ELECTRICAL_FAILURE) != 0) return true;
    
    return false;
}

bool DetectTacticalActivity() const {
    // Check radar state
    auto radar_mode = dcs_manager.GetValue(ADDR_RADAR_MODE);
    if (radar_mode == RADAR_MODE_STT) return true;  // Single Target Track
    
    // Check tracked targets
    auto targets = dcs_manager.GetValue(ADDR_TRACKED_TARGETS);
    if (targets > 0) return true;
    
    // Check weapons armed
    auto master_arm = dcs_manager.GetValue(ADDR_MASTER_ARM);
    if (master_arm != 0) return true;
    
    return false;
}
```

## Event Flow

```
DCS-BIOS State Change
    ↓
AI Monitor Detects Change
    ↓
Activity Level Updated
    ↓
AI_ACTIVITY_CHANGED Event Published
    ↓
Conversation Manager Receives Event
    ↓
Adjusts Behavior:
  - EMERGENCY → Block all commands
  - TACTICAL → Block complex commands
  - ROUTINE → Allow all commands
```

## Real Jester Voice Management

### Recommended Setup

1. Open DCS Settings → Audio
2. Set "Cockpit Voice Volume" to 20%
3. Set "Effects Volume" to 100%

This allows:
- Our voice Jester speaks normally
- Real Jester's emergency warnings still audible
- Best of both worlds

⚠️ **IMPORTANT**: Do not completely disable Real Jester!

## Testing

### Manual Testing ✅

- [x] Activity level detection
- [x] Command safety checking
- [x] Emergency blocking
- [x] Tactical filtering
- [x] Event publishing
- [x] Configuration loading
- [x] Real-time monitoring

### Integration Testing ⏳

- [ ] DCS-BIOS emergency detection (future)
- [ ] DCS-BIOS tactical detection (future)
- [ ] Full voice pipeline integration

## Files

- `src/ai_monitor/ai_activity_state.h` - Activity state structure
- `src/ai_monitor/ai_crew_monitor.h/cpp` - Monitor implementation
- `tests/ai_monitor_demo.cpp` - Interactive demo
- `src/core/types.h` - Added AI event types

## Next Steps

1. ✅ AI Crew Monitor implemented (mock mode)
2. ⏳ Integrate with Conversation Manager
3. ⏳ Add DCS-BIOS emergency detection
4. ⏳ Add DCS-BIOS tactical detection
5. ⏳ Test with real F-4E/F-14 in DCS
6. ⏳ Add UI indicators for AI activity

## See Also

- AI Integration Analysis: `AI_CREW_INTEGRATION.md`
- DCS Integration: `src/dcs/README.md`
- Conversation Engine: `src/conversation/README.md`

---

**Status**: ✅ Core Implementation Complete (Mock Mode)  
**Priority**: CRITICAL - Safety Feature  
**Next**: DCS-BIOS Integration

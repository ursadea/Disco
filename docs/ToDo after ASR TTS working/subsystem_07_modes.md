# Subsystem 07: Mode Controllers

## Overview

Mode Controllers implement the 5 operational modes that determine how voice commands are interpreted and executed. Each mode has unique behavior while sharing common infrastructure.

## Responsibilities

1. Implement 5 distinct operational modes
2. Route intents to appropriate handlers
3. Enforce mode-specific rules and constraints
4. Prevent ambiguity between modes
5. Manage mode transitions
6. Coordinate with aircraft modules and DCS

## The 5 Modes

### Mode 1: Direct Control
Simple, immediate commands to aircraft systems

### Mode 2: Sequence Execution
Multi-step, timed procedures (engine start, radar setup)

### Mode 3: Checklist Mode
Interactive challenge-response checklists

### Mode 4: Crew Command Mode
Delegate complex tasks to WSO/RIO

### Mode 5: Training Mode
Educational queries about aircraft systems

## Core Architecture

### 1. Mode Handler Interface

**Purpose:** Common interface all modes implement

**File: `src/modes/mode_handler.h`**

```cpp
#ifndef MODE_HANDLER_H
#define MODE_HANDLER_H

#include "../conversation/intent_resolver.h"
#include "../dcs/dcs_manager.h"
#include "../aircraft/aircraft_module.h"
#include <string>
#include <memory>

class ModeHandler {
public:
    virtual ~ModeHandler() = default;
    
    // Core interface
    virtual std::string GetModeName() const = 0;
    virtual std::string GetDescription() const = 0;
    
    // Intent handling
    virtual bool HandleCommand(const CommandIntent& intent) = 0;
    virtual std::string HandleQuery(const QueryIntent& intent) = 0;
    virtual bool HandleConfirmation(bool confirmed) = 0;
    virtual bool HandleNegation() = 0;
    
    // Mode lifecycle
    virtual void OnEnter() = 0;
    virtual void OnExit() = 0;
    virtual void OnUpdate(float delta_time) = 0;
    
    // State queries
    virtual bool CanSwitchMode() const = 0;
    virtual bool IsIdle() const = 0;
    virtual std::string GetStatusMessage() const = 0;
    
protected:
    DCSManager* dcs_manager_;
    IAircraftModule* aircraft_module_;
    
    friend class ModeController;
};

#endif // MODE_HANDLER_H
```

### 2. Mode Controller

**Purpose:** Manage mode switching and routing

**File: `src/modes/mode_controller.h`**

```cpp
#ifndef MODE_CONTROLLER_H
#define MODE_CONTROLLER_H

#include "mode_handler.h"
#include <map>
#include <string>
#include <memory>

class ModeController {
public:
    ModeController(DCSManager& dcs, EventBus& event_bus);
    ~ModeController();
    
    bool Initialize();
    void Shutdown();
    
    // Mode management
    bool RegisterMode(std::unique_ptr<ModeHandler> mode);
    bool SwitchMode(const std::string& mode_name);
    
    ModeHandler* GetActiveHandler() const;
    std::string GetActiveModeName() const;
    
    // Update loop
    void Update(float delta_time);
    
    // Mode queries
    std::vector<std::string> GetAvailableModes() const;
    bool IsModeAvailable(const std::string& mode_name) const;
    
private:
    void OnModeSwitch(const std::string& from, const std::string& to);
    
    DCSManager& dcs_manager_;
    EventBus& event_bus_;
    
    std::map<std::string, std::unique_ptr<ModeHandler>> modes_;
    ModeHandler* active_mode_;
    std::string active_mode_name_;
};

#endif // MODE_CONTROLLER_H
```

**File: `src/modes/mode_controller.cpp`**

```cpp
#include "mode_controller.h"
#include "../core/log_manager.h"

ModeController::ModeController(DCSManager& dcs, EventBus& event_bus)
    : dcs_manager_(dcs)
    , event_bus_(event_bus)
    , active_mode_(nullptr)
    , active_mode_name_("") {
}

ModeController::~ModeController() {
    Shutdown();
}

bool ModeController::Initialize() {
    LOG_INFO("Initializing Mode Controller");
    
    // Modes will be registered by Application during initialization
    
    return true;
}

void ModeController::Shutdown() {
    if (active_mode_) {
        active_mode_->OnExit();
        active_mode_ = nullptr;
    }
    
    modes_.clear();
}

bool ModeController::RegisterMode(std::unique_ptr<ModeHandler> mode) {
    std::string mode_name = mode->GetModeName();
    
    if (modes_.find(mode_name) != modes_.end()) {
        LOG_WARNING("Mode already registered: " + mode_name);
        return false;
    }
    
    LOG_INFO("Registered mode: " + mode_name);
    modes_[mode_name] = std::move(mode);
    
    // Set first mode as active
    if (!active_mode_) {
        SwitchMode(mode_name);
    }
    
    return true;
}

bool ModeController::SwitchMode(const std::string& mode_name) {
    auto it = modes_.find(mode_name);
    if (it == modes_.end()) {
        LOG_ERROR("Mode not found: " + mode_name);
        return false;
    }
    
    // Check if current mode allows switching
    if (active_mode_ && !active_mode_->CanSwitchMode()) {
        LOG_WARNING("Current mode does not allow switching");
        return false;
    }
    
    std::string old_mode = active_mode_name_;
    
    // Exit current mode
    if (active_mode_) {
        active_mode_->OnExit();
    }
    
    // Enter new mode
    active_mode_ = it->second.get();
    active_mode_name_ = mode_name;
    active_mode_->OnEnter();
    
    OnModeSwitch(old_mode, mode_name);
    
    LOG_INFO("Switched to mode: " + mode_name);
    return true;
}

ModeHandler* ModeController::GetActiveHandler() const {
    return active_mode_;
}

std::string ModeController::GetActiveModeName() const {
    return active_mode_name_;
}

void ModeController::Update(float delta_time) {
    if (active_mode_) {
        active_mode_->OnUpdate(delta_time);
    }
}

std::vector<std::string> ModeController::GetAvailableModes() const {
    std::vector<std::string> mode_names;
    for (const auto& pair : modes_) {
        mode_names.push_back(pair.first);
    }
    return mode_names;
}

bool ModeController::IsModeAvailable(const std::string& mode_name) const {
    return modes_.find(mode_name) != modes_.end();
}

void ModeController::OnModeSwitch(const std::string& from, const std::string& to) {
    Event evt;
    evt.type = EventType::MODE_CHANGED;
    
    struct ModeChange {
        std::string from;
        std::string to;
    };
    
    evt.data = std::make_any<ModeChange>(ModeChange{from, to});
    event_bus_.Publish(evt);
}
```

## Mode Implementations

### Mode 1: Direct Control

**File: `src/modes/direct_control_mode.h`**

```cpp
#ifndef DIRECT_CONTROL_MODE_H
#define DIRECT_CONTROL_MODE_H

#include "mode_handler.h"

class DirectControlMode : public ModeHandler {
public:
    DirectControlMode(DCSManager& dcs, IAircraftModule& aircraft);
    
    std::string GetModeName() const override { return "direct_control"; }
    std::string GetDescription() const override { 
        return "Direct aircraft control (gear, flaps, switches)"; 
    }
    
    bool HandleCommand(const CommandIntent& intent) override;
    std::string HandleQuery(const QueryIntent& intent) override;
    bool HandleConfirmation(bool confirmed) override;
    bool HandleNegation() override;
    
    void OnEnter() override;
    void OnExit() override;
    void OnUpdate(float delta_time) override;
    
    bool CanSwitchMode() const override;
    bool IsIdle() const override;
    std::string GetStatusMessage() const override;
    
private:
    DCSManager& dcs_;
    IAircraftModule& aircraft_;
    
    bool awaiting_confirmation_;
    CommandIntent pending_command_;
};

#endif // DIRECT_CONTROL_MODE_H
```

**File: `src/modes/direct_control_mode.cpp`**

```cpp
#include "direct_control_mode.h"
#include "../core/log_manager.h"

DirectControlMode::DirectControlMode(DCSManager& dcs, IAircraftModule& aircraft)
    : dcs_(dcs)
    , aircraft_(aircraft)
    , awaiting_confirmation_(false) {
    
    dcs_manager_ = &dcs;
    aircraft_module_ = &aircraft;
}

void DirectControlMode::OnEnter() {
    LOG_INFO("Entered Direct Control mode");
    awaiting_confirmation_ = false;
}

void DirectControlMode::OnExit() {
    LOG_INFO("Exited Direct Control mode");
}

void DirectControlMode::OnUpdate(float delta_time) {
    // Direct control mode is stateless, nothing to update
}

bool DirectControlMode::HandleCommand(const CommandIntent& intent) {
    LOG_DEBUG("Direct control command: " + intent.command_name);
    
    // Check if command exists in aircraft module
    auto command_def = aircraft_.GetCommand(intent.command_name);
    if (!command_def) {
        LOG_WARNING("Unknown command: " + intent.command_name);
        return false;
    }
    
    // Execute command via DCS-BIOS
    std::string control_name = command_def->dcs_control;
    std::string value;
    
    // Get value from parameters or use default
    if (intent.parameters.find("value") != intent.parameters.end()) {
        value = intent.parameters.at("value");
    } else if (intent.parameters.find("position") != intent.parameters.end()) {
        value = intent.parameters.at("position");
    } else {
        value = command_def->default_value;
    }
    
    // Send to DCS
    bool success = dcs_.ExecuteCommand(control_name, value);
    
    if (success) {
        LOG_INFO("Executed: " + control_name + " = " + value);
    } else {
        LOG_ERROR("Failed to execute: " + control_name);
    }
    
    return success;
}

std::string DirectControlMode::HandleQuery(const QueryIntent& intent) {
    // Handle state queries like "what's my fuel state?"
    
    if (intent.query_type == QueryIntent::QueryType::STATE) {
        // Query aircraft state from DCS-BIOS
        auto state_def = aircraft_.GetStateDefinition(intent.subject);
        if (!state_def) {
            return "I don't have information about " + intent.subject;
        }
        
        uint16_t value = dcs_.GetStateValue(state_def->address);
        
        // Format response
        return aircraft_.FormatStateValue(intent.subject, value);
    }
    
    return "I don't understand that query";
}

bool DirectControlMode::HandleConfirmation(bool confirmed) {
    if (!awaiting_confirmation_) {
        return false;
    }
    
    if (confirmed) {
        // Execute pending command
        HandleCommand(pending_command_);
    }
    
    awaiting_confirmation_ = false;
    return true;
}

bool DirectControlMode::HandleNegation() {
    if (awaiting_confirmation_) {
        awaiting_confirmation_ = false;
        return true;
    }
    
    return false;
}

bool DirectControlMode::CanSwitchMode() const {
    // Can always switch from direct control (it's stateless)
    return true;
}

bool DirectControlMode::IsIdle() const {
    return !awaiting_confirmation_;
}

std::string DirectControlMode::GetStatusMessage() const {
    if (awaiting_confirmation_) {
        return "Awaiting confirmation for: " + pending_command_.command_name;
    }
    return "Ready";
}
```

### Mode 2: Sequence Execution

**File: `src/modes/sequence_mode.h`**

```cpp
#ifndef SEQUENCE_MODE_H
#define SEQUENCE_MODE_H

#include "mode_handler.h"
#include "../sequencing/sequence_executor.h"

class SequenceMode : public ModeHandler {
public:
    SequenceMode(DCSManager& dcs, IAircraftModule& aircraft, SequenceExecutor& executor);
    
    std::string GetModeName() const override { return "sequence"; }
    std::string GetDescription() const override { 
        return "Execute multi-step procedures (startup, shutdown, etc.)"; 
    }
    
    bool HandleCommand(const CommandIntent& intent) override;
    std::string HandleQuery(const QueryIntent& intent) override;
    bool HandleConfirmation(bool confirmed) override;
    bool HandleNegation() override;
    
    void OnEnter() override;
    void OnExit() override;
    void OnUpdate(float delta_time) override;
    
    bool CanSwitchMode() const override;
    bool IsIdle() const override;
    std::string GetStatusMessage() const override;
    
private:
    DCSManager& dcs_;
    IAircraftModule& aircraft_;
    SequenceExecutor& executor_;
    
    bool sequence_running_;
    std::string active_sequence_name_;
};

#endif // SEQUENCE_MODE_H
```

**File: `src/modes/sequence_mode.cpp`**

```cpp
#include "sequence_mode.h"
#include "../core/log_manager.h"

SequenceMode::SequenceMode(DCSManager& dcs, IAircraftModule& aircraft, 
                           SequenceExecutor& executor)
    : dcs_(dcs)
    , aircraft_(aircraft)
    , executor_(executor)
    , sequence_running_(false)
    , active_sequence_name_("") {
    
    dcs_manager_ = &dcs;
    aircraft_module_ = &aircraft;
}

void SequenceMode::OnEnter() {
    LOG_INFO("Entered Sequence mode");
}

void SequenceMode::OnExit() {
    // Abort any running sequence
    if (sequence_running_) {
        executor_.AbortSequence();
        sequence_running_ = false;
    }
    
    LOG_INFO("Exited Sequence mode");
}

void SequenceMode::OnUpdate(float delta_time) {
    if (sequence_running_) {
        executor_.Update(delta_time);
        
        // Check if sequence completed
        if (!executor_.IsExecuting()) {
            sequence_running_ = false;
            active_sequence_name_ = "";
            LOG_INFO("Sequence completed");
        }
    }
}

bool SequenceMode::HandleCommand(const CommandIntent& intent) {
    // Check if this is a sequence command
    auto sequence_def = aircraft_.GetSequence(intent.command_name);
    if (!sequence_def) {
        LOG_WARNING("Unknown sequence: " + intent.command_name);
        return false;
    }
    
    if (sequence_running_) {
        LOG_WARNING("Sequence already running: " + active_sequence_name_);
        return false;
    }
    
    // Start sequence
    sequence_running_ = true;
    active_sequence_name_ = intent.command_name;
    
    bool success = executor_.StartSequence(*sequence_def);
    
    if (!success) {
        sequence_running_ = false;
        active_sequence_name_ = "";
    }
    
    return success;
}

std::string SequenceMode::HandleQuery(const QueryIntent& intent) {
    if (sequence_running_) {
        return "Currently executing: " + active_sequence_name_ + 
               " (" + std::to_string(executor_.GetProgress()) + "% complete)";
    }
    
    return "No sequence running";
}

bool SequenceMode::HandleConfirmation(bool confirmed) {
    // Could be used for "continue sequence?" prompts
    return false;
}

bool SequenceMode::HandleNegation() {
    if (sequence_running_) {
        // "Cancel" or "Stop" should abort sequence
        executor_.AbortSequence();
        sequence_running_ = false;
        active_sequence_name_ = "";
        LOG_INFO("Sequence aborted");
        return true;
    }
    
    return false;
}

bool SequenceMode::CanSwitchMode() const {
    // Don't allow mode switch while sequence is running
    return !sequence_running_;
}

bool SequenceMode::IsIdle() const {
    return !sequence_running_;
}

std::string SequenceMode::GetStatusMessage() const {
    if (sequence_running_) {
        return "Executing: " + active_sequence_name_;
    }
    return "Ready";
}
```

### Mode 3: Checklist Mode

**File: `src/modes/checklist_mode.h`**

```cpp
#ifndef CHECKLIST_MODE_H
#define CHECKLIST_MODE_H

#include "mode_handler.h"
#include <vector>

struct ChecklistItem {
    std::string id;
    std::string challenge;  // "Canopy?"
    std::string response;   // "Closed and locked"
    bool completed;
};

struct Checklist {
    std::string name;
    std::vector<ChecklistItem> items;
};

class ChecklistMode : public ModeHandler {
public:
    ChecklistMode(DCSManager& dcs, IAircraftModule& aircraft);
    
    std::string GetModeName() const override { return "checklist"; }
    std::string GetDescription() const override { 
        return "Interactive checklists with challenge-response"; 
    }
    
    bool HandleCommand(const CommandIntent& intent) override;
    std::string HandleQuery(const QueryIntent& intent) override;
    bool HandleConfirmation(bool confirmed) override;
    bool HandleNegation() override;
    
    void OnEnter() override;
    void OnExit() override;
    void OnUpdate(float delta_time) override;
    
    bool CanSwitchMode() const override;
    bool IsIdle() const override;
    std::string GetStatusMessage() const override;
    
private:
    void StartChecklist(const std::string& checklist_name);
    void NextItem();
    void PreviousItem();
    std::string GetCurrentChallenge() const;
    
    DCSManager& dcs_;
    IAircraftModule& aircraft_;
    
    bool checklist_active_;
    Checklist* current_checklist_;
    size_t current_item_index_;
};

#endif // CHECKLIST_MODE_H
```

**File: `src/modes/checklist_mode.cpp`**

```cpp
#include "checklist_mode.h"
#include "../core/log_manager.h"

ChecklistMode::ChecklistMode(DCSManager& dcs, IAircraftModule& aircraft)
    : dcs_(dcs)
    , aircraft_(aircraft)
    , checklist_active_(false)
    , current_checklist_(nullptr)
    , current_item_index_(0) {
    
    dcs_manager_ = &dcs;
    aircraft_module_ = &aircraft;
}

void ChecklistMode::OnEnter() {
    LOG_INFO("Entered Checklist mode");
}

void ChecklistMode::OnExit() {
    checklist_active_ = false;
    current_checklist_ = nullptr;
    LOG_INFO("Exited Checklist mode");
}

void ChecklistMode::OnUpdate(float delta_time) {
    // Checklist mode is event-driven, no continuous update needed
}

bool ChecklistMode::HandleCommand(const CommandIntent& intent) {
    // Start a checklist
    auto checklist_def = aircraft_.GetChecklist(intent.command_name);
    if (!checklist_def) {
        LOG_WARNING("Unknown checklist: " + intent.command_name);
        return false;
    }
    
    StartChecklist(intent.command_name);
    return true;
}

std::string ChecklistMode::HandleQuery(const QueryIntent& intent) {
    if (!checklist_active_) {
        return "No active checklist";
    }
    
    // Return current progress
    size_t completed = 0;
    for (const auto& item : current_checklist_->items) {
        if (item.completed) completed++;
    }
    
    return "Checklist: " + current_checklist_->name + 
           " (" + std::to_string(completed) + "/" + 
           std::to_string(current_checklist_->items.size()) + " complete)";
}

bool ChecklistMode::HandleConfirmation(bool confirmed) {
    if (!checklist_active_) {
        return false;
    }
    
    if (confirmed) {
        // Mark current item as complete
        current_checklist_->items[current_item_index_].completed = true;
        
        LOG_INFO("Checklist item completed: " + 
                current_checklist_->items[current_item_index_].id);
        
        // Move to next item
        NextItem();
        return true;
    }
    
    return false;
}

bool ChecklistMode::HandleNegation() {
    if (checklist_active_) {
        // "Negative" or "Not complete" - don't advance
        LOG_INFO("Checklist item not completed");
        return true;
    }
    
    return false;
}

void ChecklistMode::StartChecklist(const std::string& checklist_name) {
    current_checklist_ = aircraft_.GetChecklist(checklist_name);
    if (!current_checklist_) {
        LOG_ERROR("Checklist not found: " + checklist_name);
        return;
    }
    
    checklist_active_ = true;
    current_item_index_ = 0;
    
    // Reset completion status
    for (auto& item : current_checklist_->items) {
        item.completed = false;
    }
    
    LOG_INFO("Started checklist: " + checklist_name);
    
    // Announce first item
    // TTS will speak: current_checklist_->items[0].challenge
}

void ChecklistMode::NextItem() {
    current_item_index_++;
    
    if (current_item_index_ >= current_checklist_->items.size()) {
        // Checklist complete
        LOG_INFO("Checklist completed: " + current_checklist_->name);
        checklist_active_ = false;
        current_checklist_ = nullptr;
        // TTS: "Checklist complete"
        return;
    }
    
    // Announce next item
    // TTS will speak: current_checklist_->items[current_item_index_].challenge
}

std::string ChecklistMode::GetCurrentChallenge() const {
    if (!checklist_active_ || !current_checklist_) {
        return "";
    }
    
    return current_checklist_->items[current_item_index_].challenge;
}

bool ChecklistMode::CanSwitchMode() const {
    // Allow mode switch even during checklist
    // (User might want to pause checklist and come back)
    return true;
}

bool ChecklistMode::IsIdle() const {
    return !checklist_active_;
}

std::string ChecklistMode::GetStatusMessage() const {
    if (checklist_active_) {
        return "Checklist: " + current_checklist_->name + 
               " (item " + std::to_string(current_item_index_ + 1) + "/" +
               std::to_string(current_checklist_->items.size()) + ")";
    }
    return "Ready";
}
```

### Mode 4: Crew Command Mode

**File: `src/modes/crew_command_mode.h`**

```cpp
#ifndef CREW_COMMAND_MODE_H
#define CREW_COMMAND_MODE_H

#include "mode_handler.h"
#include "../sequencing/sequence_executor.h"

class CrewCommandMode : public ModeHandler {
public:
    CrewCommandMode(DCSManager& dcs, IAircraftModule& aircraft, 
                    SequenceExecutor& executor);
    
    std::string GetModeName() const override { return "crew_command"; }
    std::string GetDescription() const override { 
        return "Delegate tasks to WSO/RIO"; 
    }
    
    bool HandleCommand(const CommandIntent& intent) override;
    std::string HandleQuery(const QueryIntent& intent) override;
    bool HandleConfirmation(bool confirmed) override;
    bool HandleNegation() override;
    
    void OnEnter() override;
    void OnExit() override;
    void OnUpdate(float delta_time) override;
    
    bool CanSwitchMode() const override;
    bool IsIdle() const override;
    std::string GetStatusMessage() const override;
    
private:
    DCSManager& dcs_;
    IAircraftModule& aircraft_;
    SequenceExecutor& executor_;
    
    bool task_in_progress_;
    std::string active_task_name_;
};

#endif // CREW_COMMAND_MODE_H
```

**File: `src/modes/crew_command_mode.cpp`**

```cpp
#include "crew_command_mode.h"
#include "../core/log_manager.h"

CrewCommandMode::CrewCommandMode(DCSManager& dcs, IAircraftModule& aircraft,
                                 SequenceExecutor& executor)
    : dcs_(dcs)
    , aircraft_(aircraft)
    , executor_(executor)
    , task_in_progress_(false)
    , active_task_name_("") {
    
    dcs_manager_ = &dcs;
    aircraft_module_ = &aircraft;
}

void CrewCommandMode::OnEnter() {
    LOG_INFO("Entered Crew Command mode");
}

void CrewCommandMode::OnExit() {
    if (task_in_progress_) {
        executor_.AbortSequence();
        task_in_progress_ = false;
    }
    
    LOG_INFO("Exited Crew Command mode");
}

void CrewCommandMode::OnUpdate(float delta_time) {
    if (task_in_progress_) {
        executor_.Update(delta_time);
        
        if (!executor_.IsExecuting()) {
            task_in_progress_ = false;
            LOG_INFO("Crew task completed: " + active_task_name_);
            active_task_name_ = "";
            // TTS: "Task complete"
        }
    }
}

bool CrewCommandMode::HandleCommand(const CommandIntent& intent) {
    // Crew commands are similar to sequences but from crew perspective
    auto crew_task = aircraft_.GetCrewTask(intent.command_name);
    if (!crew_task) {
        LOG_WARNING("Unknown crew task: " + intent.command_name);
        return false;
    }
    
    if (task_in_progress_) {
        LOG_WARNING("Crew already busy: " + active_task_name_);
        // TTS: "I'm working on " + active_task_name_
        return false;
    }
    
    task_in_progress_ = true;
    active_task_name_ = intent.command_name;
    
    // TTS: "Roger, working on " + task_name
    
    bool success = executor_.StartSequence(*crew_task);
    
    if (!success) {
        task_in_progress_ = false;
        active_task_name_ = "";
    }
    
    return success;
}

std::string CrewCommandMode::HandleQuery(const QueryIntent& intent) {
    if (intent.query_type == QueryIntent::QueryType::STATUS) {
        if (task_in_progress_) {
            return "Working on: " + active_task_name_;
        }
        return "Ready for tasking";
    }
    
    return "Unknown query";
}

bool CrewCommandMode::HandleConfirmation(bool confirmed) {
    // Could be used for "continue?" prompts
    return false;
}

bool CrewCommandMode::HandleNegation() {
    if (task_in_progress_) {
        // "Cancel" or "Belay that"
        executor_.AbortSequence();
        task_in_progress_ = false;
        LOG_INFO("Crew task aborted: " + active_task_name_);
        active_task_name_ = "";
        return true;
    }
    
    return false;
}

bool CrewCommandMode::CanSwitchMode() const {
    // Don't allow mode switch while crew is busy
    return !task_in_progress_;
}

bool CrewCommandMode::IsIdle() const {
    return !task_in_progress_;
}

std::string CrewCommandMode::GetStatusMessage() const {
    if (task_in_progress_) {
        return "Working on: " + active_task_name_;
    }
    return "Ready";
}
```

### Mode 5: Training Mode

**File: `src/modes/training_mode.h`**

```cpp
#ifndef TRAINING_MODE_H
#define TRAINING_MODE_H

#include "mode_handler.h"
#include <map>

class TrainingMode : public ModeHandler {
public:
    TrainingMode(DCSManager& dcs, IAircraftModule& aircraft);
    
    std::string GetModeName() const override { return "training"; }
    std::string GetDescription() const override { 
        return "Educational queries about aircraft systems"; 
    }
    
    bool HandleCommand(const CommandIntent& intent) override;
    std::string HandleQuery(const QueryIntent& intent) override;
    bool HandleConfirmation(bool confirmed) override;
    bool HandleNegation() override;
    
    void OnEnter() override;
    void OnExit() override;
    void OnUpdate(float delta_time) override;
    
    bool CanSwitchMode() const override;
    bool IsIdle() const override;
    std::string GetStatusMessage() const override;
    
private:
    std::string LookupKnowledge(const std::string& topic) const;
    
    DCSManager& dcs_;
    IAircraftModule& aircraft_;
    
    // Knowledge base (could be loaded from JSON files)
    std::map<std::string, std::string> knowledge_base_;
};

#endif // TRAINING_MODE_H
```

**File: `src/modes/training_mode.cpp`**

```cpp
#include "training_mode.h"
#include "../core/log_manager.h"

TrainingMode::TrainingMode(DCSManager& dcs, IAircraftModule& aircraft)
    : dcs_(dcs)
    , aircraft_(aircraft) {
    
    dcs_manager_ = &dcs;
    aircraft_module_ = &aircraft;
    
    // Load knowledge base from aircraft module
    // This would typically load from JSON files
    knowledge_base_["engine_start"] = "To start the engines, first ensure battery is on, "
                                     "then set throttles to idle, turn on ignition, "
                                     "and monitor for spool-up.";
    
    knowledge_base_["radar_setup"] = "The radar has multiple modes: TWS for tracking "
                                    "multiple targets, RWS for searching, and STT for "
                                    "locking a single target.";
    
    // ... more knowledge entries would be loaded from files
}

void TrainingMode::OnEnter() {
    LOG_INFO("Entered Training mode");
}

void TrainingMode::OnExit() {
    LOG_INFO("Exited Training mode");
}

void TrainingMode::OnUpdate(float delta_time) {
    // Training mode is stateless, no update needed
}

bool TrainingMode::HandleCommand(const CommandIntent& intent) {
    // Training mode doesn't execute commands, only answers questions
    LOG_WARNING("Training mode doesn't execute commands");
    return false;
}

std::string TrainingMode::HandleQuery(const QueryIntent& intent) {
    if (intent.query_type == QueryIntent::QueryType::PROCEDURE) {
        // "How do I start the engines?"
        return LookupKnowledge(intent.subject);
    }
    
    if (intent.query_type == QueryIntent::QueryType::CAPABILITY) {
        // "Can I fire AIM-7 in this mode?"
        auto capability = aircraft_.GetCapabilityInfo(intent.subject);
        if (capability.empty()) {
            return "I don't have information about that";
        }
        return capability;
    }
    
    return "I don't understand that question";
}

bool TrainingMode::HandleConfirmation(bool confirmed) {
    // Not used in training mode
    return false;
}

bool TrainingMode::HandleNegation() {
    // Not used in training mode
    return false;
}

std::string TrainingMode::LookupKnowledge(const std::string& topic) const {
    auto it = knowledge_base_.find(topic);
    if (it != knowledge_base_.end()) {
        return it->second;
    }
    
    return "I don't have information about " + topic;
}

bool TrainingMode::CanSwitchMode() const {
    // Can always switch from training mode
    return true;
}

bool TrainingMode::IsIdle() const {
    // Training mode is always idle (stateless)
    return true;
}

std::string TrainingMode::GetStatusMessage() const {
    return "Ready to answer questions";
}
```

## Integration with Application

**In `src/core/application.cpp`:**

```cpp
bool Application::Initialize() {
    // ... other initialization
    
    // Initialize mode controller
    mode_controller_ = std::make_unique<ModeController>(*dcs_manager_, *event_bus_);
    mode_controller_->Initialize();
    
    // Register all modes
    auto direct_mode = std::make_unique<DirectControlMode>(
        *dcs_manager_, *aircraft_module_);
    mode_controller_->RegisterMode(std::move(direct_mode));
    
    auto sequence_mode = std::make_unique<SequenceMode>(
        *dcs_manager_, *aircraft_module_, *sequence_executor_);
    mode_controller_->RegisterMode(std::move(sequence_mode));
    
    auto checklist_mode = std::make_unique<ChecklistMode>(
        *dcs_manager_, *aircraft_module_);
    mode_controller_->RegisterMode(std::move(checklist_mode));
    
    auto crew_mode = std::make_unique<CrewCommandMode>(
        *dcs_manager_, *aircraft_module_, *sequence_executor_);
    mode_controller_->RegisterMode(std::move(crew_mode));
    
    auto training_mode = std::make_unique<TrainingMode>(
        *dcs_manager_, *aircraft_module_);
    mode_controller_->RegisterMode(std::move(training_mode));
    
    // Set default mode
    std::string default_mode = config_->Get<std::string>("modes.default_mode", "direct_control");
    mode_controller_->SwitchMode(default_mode);
    
    return true;
}

int Application::Run() {
    // Main loop
    auto last_time = std::chrono::steady_clock::now();
    
    while (running_) {
        auto current_time = std::chrono::steady_clock::now();
        float delta_time = std::chrono::duration<float>(current_time - last_time).count();
        last_time = current_time;
        
        // Update mode controller
        mode_controller_->Update(delta_time);
        
        // ... rest of main loop
    }
    
    return 0;
}
```

## Testing Strategy

### Unit Tests

```cpp
TEST(ModeController, RegisterMode) {
    DCSManager dcs_mock;
    EventBus event_bus;
    ModeController controller(dcs_mock, event_bus);
    
    auto mode = std::make_unique<DirectControlMode>(dcs_mock, aircraft_mock);
    ASSERT_TRUE(controller.RegisterMode(std::move(mode)));
    
    EXPECT_TRUE(controller.IsModeAvailable("direct_control"));
}

TEST(ModeController, SwitchMode) {
    ModeController controller(dcs_mock, event_bus);
    // Register modes...
    
    ASSERT_TRUE(controller.SwitchMode("checklist"));
    EXPECT_EQ(controller.GetActiveModeName(), "checklist");
}

TEST(DirectControlMode, HandleCommand) {
    DirectControlMode mode(dcs_mock, aircraft_mock);
    
    CommandIntent intent;
    intent.command_name = "gear_down";
    intent.parameters["position"] = "down";
    
    EXPECT_TRUE(mode.HandleCommand(intent));
    
    // Verify DCS command was sent
    EXPECT_TRUE(dcs_mock.CommandWasSent("GEAR_LEVER", "1"));
}
```

## Implementation Steps

### Step 1: Core Infrastructure (1 day)
- [ ] Create mode_handler.h interface
- [ ] Create mode_controller.h/.cpp
- [ ] Add EventType::MODE_CHANGED
- [ ] Test mode registration and switching

### Step 2: Direct Control Mode (1 day)
- [ ] Implement direct_control_mode.h/.cpp
- [ ] Test with aircraft module
- [ ] Verify DCS commands execute

### Step 3: Sequence Mode (1 day)
- [ ] Implement sequence_mode.h/.cpp
- [ ] Integrate with SequenceExecutor
- [ ] Test sequence execution

### Step 4: Checklist Mode (1 day)
- [ ] Implement checklist_mode.h/.cpp
- [ ] Test challenge-response flow
- [ ] Verify completion tracking

### Step 5: Crew Command Mode (1 day)
- [ ] Implement crew_command_mode.h/.cpp
- [ ] Test task delegation
- [ ] Verify status queries work

### Step 6: Training Mode (1 day)
- [ ] Implement training_mode.h/.cpp
- [ ] Load knowledge base from files
- [ ] Test queries

### Step 7: Integration & Testing (1 day)
- [ ] Integrate with Application
- [ ] Test mode switching in conversation flow
- [ ] End-to-end testing with voice input

## Deliverables

1. ✅ ModeHandler interface
2. ✅ ModeController implementation
3. ✅ All 5 mode implementations
4. ✅ Mode switching logic
5. ✅ Integration with ConversationManager
6. ✅ Unit tests for all modes
7. ✅ Integration tests

## Success Criteria

- All 5 modes implement correctly
- Can switch between modes seamlessly
- Each mode handles its intents appropriately
- Modes prevent switching when busy
- Status messages are informative
- All tests pass

---

**Estimated Time:** 7 days
**Priority:** High (needed for operational functionality)


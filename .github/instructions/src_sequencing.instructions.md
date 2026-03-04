# src/sequencing - Sequence and Checklist Engine (NEW)

## Purpose
Modern implementation of sequences and checklists. This is the ACTIVE implementation - do NOT use src/sequences (legacy).

## Key Files
- `SequenceDefinition.h/cpp` - Sequence data model
- `SequenceRunner.h/cpp` - Sequence execution engine
- `ChecklistDefinition.h/cpp` - Checklist data model
- `ChecklistLibrary.h/cpp` - Checklist storage/lookup
- `ChecklistManager.h/cpp` - Checklist state and progression

## Data Format (JSON)

### Checklist Format
```json
{
    "id": "f4e_cold_start",
    "name": "F-4E Cold Start",
    "items": [
        {
            "challenge": "Battery switch",
            "response": "ON"
        },
        {
            "challenge": "Generator switches",
            "response": "Both ON"
        }
    ]
}
```

### Sequence Format
```json
{
    "id": "landing_gear_down",
    "name": "Lower Landing Gear",
    "steps": [
        {
            "action": "LANDING_GEAR_TOGGLE",
            "delay_ms": 500
        },
        {
            "action": "VERIFY_GEAR_DOWN",
            "delay_ms": 0
        }
    ]
}
```

## Patterns to Follow

### Loading Checklists
```cpp
ChecklistLibrary library;
library.LoadFromDirectory("data/checklists/");

auto checklist = library.GetChecklist("f4e_cold_start");
if (checklist) {
    ChecklistManager manager;
    manager.StartChecklist(checklist);
}
```

### Running Sequences
```cpp
SequenceDefinition sequence;
sequence.LoadFromFile("data/sequences/landing_gear.json");

SequenceRunner runner(exportInterface_);
runner.RunSequence(sequence);
```

### Checklist Progression
```cpp
ChecklistManager manager;
manager.StartChecklist(checklist);

// User acknowledges item
manager.AcknowledgeCurrentItem();

// Get current state for UI
auto state = manager.GetUIState();
// state contains: checklist, currentIndex, isComplete
```

## Integration Points

### With Intent Pipeline
```cpp
// In IntentPipeline when RunSequence intent received:
if (intent.type == IntentType::RunSequence) {
    auto sequence = sequenceLibrary_->GetSequence(intent.sequenceId);
    sequenceRunner_->RunSequence(sequence);
}
```

### With DCS Export Interface
```cpp
// SequenceRunner sends commands via export interface
for (const auto& step : sequence.steps) {
    exportInterface_->SendClick(step.device, step.code, step.value);
    std::this_thread::sleep_for(std::chrono::milliseconds(step.delay_ms));
}
```

### With UI
```cpp
// ChecklistManager emits events for UI updates
void ChecklistManager::AcknowledgeCurrentItem() {
    currentIndex_++;
    
    // Emit event for UI
    ChecklistUIState state = GetUIState();
    eventQueue_->push(EventType::ChecklistStateChanged, state);
}
```

## Common Issues

### ❌ Don't: Use legacy src/sequences headers
```cpp
#include "sequences/sequence_runner.h"  // LEGACY - WRONG
#include "sequences/checklist_engine.h" // LEGACY - WRONG
```

### ✅ Do: Use src/sequencing headers
```cpp
#include "sequencing/SequenceRunner.h"
#include "sequencing/ChecklistManager.h"
```

### ❌ Don't: Mix checklist formats
```json
// Old format (don't use):
{
    "checklist": "F-4E Cold Start",
    "steps": ["Battery ON", "Generators ON"]
}
```

### ✅ Do: Use modern challenge/response format
```json
{
    "id": "f4e_cold_start",
    "name": "F-4E Cold Start",
    "items": [
        {"challenge": "Battery switch", "response": "ON"}
    ]
}
```

## Current Gaps
- Sequence execution to DCS needs full click dispatch completion
- Only subset of sequences in modern format
- Need more comprehensive error handling

## When Adding Code Here
1. Maintain ChecklistDefinition format with `id`, `name`, `items[]`
2. Ensure SequenceRunner has access to DiscoExportInterface
3. Emit UI events for state changes
4. Add unit tests in tests/sequencing/
5. Never reference src/sequences/ (legacy)
6. Validate JSON schemas on load
7. Handle missing/malformed data gracefully

## Testing
```cpp
TEST(ChecklistLibraryTest, LoadFromDirectory) {
    ChecklistLibrary library;
    ASSERT_TRUE(library.LoadFromDirectory("test_data/checklists/"));
    
    auto checklist = library.GetChecklist("test_checklist");
    ASSERT_NE(checklist, nullptr);
    EXPECT_EQ(checklist->name, "Test Checklist");
}
```

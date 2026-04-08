#pragma once
// =============================================================================
// disco-io/include/control_types.h
// Shared data structures for the DCS-BIOS control definition schema.
// All types are in namespace disco_io.
// =============================================================================

#include <cstdint>
#include <string>
#include <vector>

namespace disco_io {

// ---------------------------------------------------------------------------
// Output types
// ---------------------------------------------------------------------------

enum class OutputType {
    Integer,
    String
};

// ---------------------------------------------------------------------------
// Input interface types  (maps 1:1 to DCS-BIOS protocol command types)
// ---------------------------------------------------------------------------

enum class InputInterface {
    SetState,       // <ID> <integer>\n
    FixedStep,      // <ID> INC\n  |  <ID> DEC\n
    VariableStep,   // <ID> +N\n   |  <ID> -N\n
    Action          // <ID> TOGGLE\n  |  <ID> 0\n  |  <ID> 1\n
};

// ---------------------------------------------------------------------------
// OutputDef — describes one output slot in the 64 KB address space
// ---------------------------------------------------------------------------

struct OutputDef {
    OutputType  type            = OutputType::Integer;

    // --- Integer fields (type == Integer) ---
    uint16_t    address         = 0;    // address of the 16-bit word (always even)
    uint16_t    mask            = 0;    // bitmask within that word
    uint8_t     shift_by        = 0;    // right-shift after masking
    uint16_t    max_value       = 0;    // maximum decoded integer value

    // --- String fields (type == String) ---
    uint16_t    max_length      = 0;    // byte length of the string slot

    // --- Informational ---
    std::string suffix;                 // units / display suffix (e.g. "kts", "")
    std::string description;
};

// ---------------------------------------------------------------------------
// InputDef — describes one input interface on a control
// ---------------------------------------------------------------------------

struct InputDef {
    InputInterface  interface_type  = InputInterface::SetState;
    uint16_t        max_value       = 0;    // set_state / variable_step upper bound
    int             suggested_step  = 0;    // variable_step default delta
    std::string     argument;               // action: the expected argument string
    std::string     description;
};

// ---------------------------------------------------------------------------
// ControlDef — complete definition of one cockpit control
// ---------------------------------------------------------------------------

struct ControlDef {
    std::string            identifier;      // e.g. "MASTER_ARM_SW"
    std::string            category;        // e.g. "Weapons"
    std::string            description;     // human-readable label
    std::string            control_type;    // "selector", "led", "display", "action", …

    std::vector<InputDef>  inputs;
    std::vector<OutputDef> outputs;
};

} // namespace disco_io

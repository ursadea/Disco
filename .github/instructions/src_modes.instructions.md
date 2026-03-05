---
applyTo: ["src/modes/**/*.cpp", "src/modes/**/*.h"]
---
# Modes & Aircraft Modules
* **CRITICAL - Constructors:** Aircraft modules (e.g., `F4EModule`) MUST explicitly call `InitializeControls()`, `InitializeWeapons()`, and `InitializeChecklists()` inside their constructor. Do not use defaulted constructors (`= default`).
* **Validation:** Before dispatching commands, verify the `controlId` exists in the aircraft's `controls_` map.
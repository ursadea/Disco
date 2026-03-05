---
applyTo: ["src/sequencing/**/*.cpp", "src/sequencing/**/*.h"]
---
# Sequencing & Checklists
* **Namespace/Path:** Use `src/sequencing/` exclusively (`SequenceDefinition`, `SequenceRunner`). NEVER include headers from the legacy `src/sequences/` directory.
* **Execution:** `SequenceRunner` requires the `DiscoExportInterface` to execute physical clicks in DCS.
* **UI:** Ensure `ChecklistManager` emits events to the UI queue (`ChecklistUIState`) upon item progression.
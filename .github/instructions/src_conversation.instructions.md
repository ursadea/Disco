---
applyTo: ["src/conversation/**/*.cpp", "src/conversation/**/*.h"]
---
# Intent Pipeline Rules
* **Architecture:** Prefer the Phrase-based pipeline (`PhraseResolver`, `IntentPipeline`) over the legacy Pattern-based system (`PatternMatcher`).
* **Validation:** Always validate intent `confidence` (handle `< 0.5f` gracefully) and verify required fields (e.g., `controlId`, `sequenceId`) exist before routing to the Mode Controller.
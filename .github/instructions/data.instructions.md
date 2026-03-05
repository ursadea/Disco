---
applyTo: "data/**/*.json"
---
# Data Definition Rules
* **Strict Naming Alignment:** `controlId` (Intents), `ACTION_NAME` (Command Table), and C++ `controls_` map keys MUST match exactly using `UPPERCASE_WITH_UNDERSCORES`.
* **Checklist Schema:** Use the modern format exclusively: `id`, `name`, and an `items` array containing `challenge` and `response` keys. Never use the legacy `steps` array.
* **Sequence Schema:** Steps must reference valid command table actions and include a `delay_ms` value.
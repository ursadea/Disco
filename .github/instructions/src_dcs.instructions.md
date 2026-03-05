---
applyTo: ["src/dcs/**/*.cpp", "src/dcs/**/*.h"]
---
# DCS Export Rules
* **Architecture:** Use `DiscoExportInterface` and `DiscoCommandTable`. NEVER use the legacy `DCSConnection` or `DCSManager` stack.
* **Commands:** Never hardcode device/code/value integers. Always look up actions dynamically via `DiscoCommandTable::GetAction(controlId)`.
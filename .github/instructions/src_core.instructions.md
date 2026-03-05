---
applyTo: ["src/core/**/*.cpp", "src/core/**/*.h"]
---
# Core Rules
* **Logging:** Exclusively use `DISCO_LOG_INFO`, `DISCO_LOG_DEBUG`, etc. Never use `std::cout`.
* **Naming:** The application is "Disco". Do not generate logs or strings containing "Jester".
* **Lifecycle:** `MainLoop` must monitor a graceful shutdown flag (e.g., `shouldShutdown_`); do not create infinite `while(true)` loops.
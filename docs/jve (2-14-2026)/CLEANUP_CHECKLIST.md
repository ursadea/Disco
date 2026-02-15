# JVE Integration Preparation - Detailed Cleanup Checklist
**Start Date:** February 15, 2026  
**Target Completion:** February 19, 2026 (4 days)  
**Owner:** Development Team

---

## Phase 1: Code Cleanup (2 days)

### Task 1.1: Remove Broken Piper TTS Implementation

- [ ] **Review files before deletion**
  ```
  File: src/tts/piper_tts_engine.h (200 lines)
  File: src/tts/piper_tts_engine.cpp (500 lines)
  ```
  
- [ ] **Verify replacements exist**
  - [x] src/tts/tts_engine.h (good interface - KEEP)
  - [x] src/tts/mock_tts_engine.h/cpp (for testing - KEEP)
  - [x] src/tts/tts_result.h (needed - KEEP)
  - [x] src/tts/tts_manager.h/cpp (will update - KEEP)

- [ ] **Delete broken implementation**
  ```powershell
  Remove-Item src\tts\piper_tts_engine.h
  Remove-Item src\tts\piper_tts_engine.cpp
  ```

- [ ] **Update CMakeLists.txt**
  - [ ] Remove from TTS_SOURCES the conditional Piper engine addition
  - [ ] Remove: `if(JESTER_BUILD_TTS)` block for piper_tts_engine.cpp
  - [ ] Remove: `list(APPEND TTS_SOURCES src/tts/piper_tts_engine.cpp)`
  - [ ] Keep: Mock TTS engine (still needed for testing)

- [ ] **Verify build still works**
  ```powershell
  cmake -B build -G "Visual Studio 17 2022" -A x64
  cmake --build build --config Release 2>&1 | grep -i error
  ```

### Task 1.2: Remove ONNX Runtime Integration

- [ ] **Identify ONNX Runtime references**
  ```
  CMakeLists.txt (lines 80-130 approximately)
  cmake/dependencies.cmake (if exists)
  Include paths in TTS files
  ```

- [ ] **Update CMakeLists.txt**
  - [ ] Remove ONNX Runtime detection block
  - [ ] Remove: `set(ONNXRUNTIME_ROOT ...)`
  - [ ] Remove: `set(ONNXRUNTIME_INCLUDE_DIR ...)`
  - [ ] Remove: `set(ONNXRUNTIME_LIB ...)`
  - [ ] Remove: ONNX Runtime status messages
  - [ ] Keep: Comments noting JVE will provide this

- [ ] **Update cmake/dependencies.cmake**
  - [ ] Remove ONNX Runtime FetchContent section (if exists)
  - [ ] Remove ONNX Runtime messages
  - [ ] Add comment: "ONNX Runtime provided by Lean JVE"

- [ ] **Verify cmake configuration**
  ```powershell
  cmake -B build -G "Visual Studio 17 2022" -A x64 2>&1 | grep -i onnx
  # Should return nothing or only comment references
  ```

### Task 1.3: Clean Up Conditional Compilation

- [ ] **Remove JESTER_HAS_ONNX compile flag**
  - [ ] Find all occurrences: `grep -r "JESTER_HAS_ONNX" src/`
  - [ ] Remove from piper_tts_engine.h `#ifdef JESTER_HAS_ONNX` guards
  - [ ] Remove compile definitions from CMakeLists.txt

- [ ] **Update comments**
  - [ ] Find `// NOTE: Requires ONNX Runtime` comments
  - [ ] Replace with: `// Will be provided by Lean JVE`

### Task 1.4: Update Piper Model References

- [ ] **Check external/piper_model/ directory**
  ```
  Files:
  - en_US-joe-medium.onnx (model file)
  - en_US-joe-medium.onnx.json (config)
  - config-piper.json (if exists)
  ```

- [ ] **Create README in external/piper_model/**
  ```markdown
  # Deprecated - Piper Model Files
  
  These files are no longer used. Voice synthesis is now provided by Lean JVE.
  See: docs/jve/JVE_QUICK_START.md
  
  These files can be deleted after JVE integration is complete.
  ```

- [ ] **Do NOT delete yet** - will remove after JVE integration verified
  - [ ] Add .gitignore entry for old models (post-JVE)

### Task 1.5: Remove Broken ASR Stubs

- [ ] **Check for Whisper.cpp references**
  ```
  Files: cmake/dependencies.cmake, CMakeLists.txt
  Search: "whisper", "Whisper.cpp"
  ```

- [ ] **Remove from cmake/dependencies.cmake**
  - [ ] Delete Whisper.cpp FetchContent section (usually commented)
  - [ ] Delete related comments and messages

- [ ] **Update src/asr/ files**
  - [ ] Keep: asr_engine.h (good interface)
  - [ ] Keep: asr_result.h (good structure)
  - [ ] Keep: mock_asr_engine.h/cpp (for testing)
  - [ ] Keep: asr_manager.h/cpp (will update for JVE)
  - [ ] Remove: Any TODO comments about Whisper integration

- [ ] **Clean up comments**
  - [ ] Find: `// TODO: Integrate Whisper` comments
  - [ ] Replace: `// JVE provides ASR functionality`

### Task 1.6: Verify Build After Code Cleanup

- [ ] **Clean previous build**
  ```powershell
  Remove-Item -Recurse build/ -Force -ErrorAction SilentlyContinue
  ```

- [ ] **Reconfigure CMake**
  ```powershell
  cmake -B build -G "Visual Studio 17 2022" -A x64
  ```

- [ ] **Build entire project**
  ```powershell
  cmake --build build --config Release
  ```

- [ ] **Check for errors**
  - [ ] No compilation errors
  - [ ] No linker errors
  - [ ] No missing file errors
  - [ ] Build time <30 seconds (was longer with Piper)

- [ ] **Verify executable runs**
  ```powershell
  .\build\bin\JesterVoiceControlSystem.exe
  # Should start and not crash (Phase 0 base functionality)
  ```

---

## Phase 2: Test File Cleanup (1 day)

### Task 2.1: Remove Piper-Specific Tests

- [ ] **Identify Piper test files**
  ```
  tests/test_piper_debug.cpp
  tests/test_loadvoice.cpp
  tests/tts_demo.cpp
  tests/test_text_mode.cpp
  ```

- [ ] **Verify no dependencies on these tests**
  ```powershell
  grep -r "test_piper\|test_loadvoice\|tts_demo\|test_text_mode" CMakeLists.txt
  # Should return nothing (or only in deleted sections)
  ```

- [ ] **Delete test files**
  ```powershell
  Remove-Item tests/test_piper_debug.cpp
  Remove-Item tests/test_loadvoice.cpp
  Remove-Item tests/tts_demo.cpp
  Remove-Item tests/test_text_mode.cpp
  ```

- [ ] **Update CMakeLists.txt**
  - [ ] Remove any add_executable() calls for these tests
  - [ ] Remove any target_link_libraries() for these tests
  - [ ] Verify other tests still compile

### Task 2.2: Keep and Verify Functional Tests

- [ ] **Keep these tests (they still work)**
  - [x] tests/test_miniaudio.cpp (audio subsystem)
  - [x] tests/audio_demo.cpp (audio integration)
  - [x] tests/conversation_demo.cpp (conversation system)
  - [x] tests/dcs_demo.cpp (DCS integration)
  - [x] tests/asr_demo.cpp (will update for JVE)
  - [x] tests/ui_demo.cpp (UI system)

- [ ] **Verify they still compile**
  ```powershell
  cmake --build build --config Release --target test_miniaudio
  cmake --build build --config Release --target audio_demo
  # etc.
  ```

### Task 2.3: Create JVE Test Placeholders

- [ ] **Create tests/test_jve_tts.cpp**
  ```cpp
  // Placeholder - will be implemented during JVE integration
  #include <iostream>
  int main() {
      std::cout << "JVE TTS tests coming soon\n";
      return 0;
  }
  ```

- [ ] **Create tests/test_jve_asr.cpp**
  ```cpp
  // Placeholder - will be implemented during JVE integration
  #include <iostream>
  int main() {
      std::cout << "JVE ASR tests coming soon\n";
      return 0;
  }
  ```

- [ ] **Create tests/test_jve_full.cpp**
  ```cpp
  // Placeholder - end-to-end JVE test
  #include <iostream>
  int main() {
      std::cout << "JVE full integration test coming soon\n";
      return 0;
  }
  ```

- [ ] **Add to CMakeLists.txt** (as disabled for now)
  ```cmake
  # JVE tests (enabled after JVE integration)
  # add_executable(test_jve_tts tests/test_jve_tts.cpp)
  # add_executable(test_jve_asr tests/test_jve_asr.cpp)
  # add_executable(test_jve_full tests/test_jve_full.cpp)
  ```

---

## Phase 3: Build System Simplification (1 day)

### Task 3.1: Simplify CMakeLists.txt

- [ ] **Review current state**
  ```powershell
  wc -l CMakeLists.txt  # Count lines
  # Currently ~400 lines, target: ~300 lines
  ```

- [ ] **Remove dead CMake code**
  - [ ] Remove Piper voice model download section
  - [ ] Remove ONNX Runtime download handling
  - [ ] Remove related message() calls
  - [ ] Remove #ifdef guards for ONNX

- [ ] **Clean up option definitions**
  - [ ] Remove: `option(JESTER_BUILD_TTS ...)`
  - [ ] Remove: `option(JESTER_BUILD_ASR ...)`
  - [ ] Remove: `option(JESTER_DOWNLOAD_MODELS ...)`
  - [ ] Keep: `option(JESTER_BUILD_TESTS ...)`
  - [ ] Keep: `option(JESTER_BUILD_AUDIO ...)`

- [ ] **Update conditional includes**
  - [ ] Review: `if(JESTER_BUILD_TTS) ... endif()`
  - [ ] Remove Piper-specific sections
  - [ ] Keep audio subsystem conditionals

- [ ] **Simplify source file organization**
  ```cmake
  # BEFORE: 
  set(TTS_SOURCES
      src/tts/mock_tts_engine.cpp
      src/tts/tts_manager.cpp
      src/tts/piper_tts_engine.cpp  # ← Remove this conditional
  )
  
  # AFTER:
  set(TTS_SOURCES
      src/tts/mock_tts_engine.cpp
      src/tts/tts_manager.cpp
  )
  ```

### Task 3.2: Add JVE Preparation Comments

- [ ] **Add CMakeLists.txt comment block**
  ```cmake
  # ========================================
  # Lean JVE Integration (Phase 1)
  # ========================================
  # Voice synthesis and recognition will be provided by Lean JVE.
  # See: docs/jve/JVE_DETAILED_IMPLEMENTATION.md
  # 
  # After JVE integration:
  # - add_subdirectory(lean_jve)
  # - target_link_libraries(JesterVoiceControlSystem PRIVATE lean_jve)
  # ========================================
  ```

### Task 3.3: Test Simplified Build

- [ ] **Clean build directory**
  ```powershell
  Remove-Item -Recurse build/ -Force
  ```

- [ ] **Configure CMake**
  ```powershell
  cmake -B build -G "Visual Studio 17 2022" -A x64
  ```

- [ ] **Verify configuration**
  - [ ] No ONNX Runtime messages
  - [ ] No Piper messages
  - [ ] No model download messages
  - [ ] Audio subsystem configured correctly

- [ ] **Full build**
  ```powershell
  cmake --build build --config Release
  ```

- [ ] **Check build artifacts**
  ```powershell
  ls build/bin/
  # Should contain: JesterVoiceControlSystem.exe (and no extra DLLs from Piper)
  ```

---

## Phase 4: Documentation Cleanup (1 day)

### Task 4.1: Remove Obsolete Documentation

- [ ] **Identify files to delete**
  ```
  TTS_INTEGRATION_ROADMAP.md (Piper-focused)
  master_implementation_plan.md (pre-JVE)
  ```

- [ ] **Verify no cross-references**
  ```powershell
  grep -r "TTS_INTEGRATION_ROADMAP\|master_implementation_plan" docs/
  # Should return nothing
  ```

- [ ] **Delete files**
  ```powershell
  Remove-Item TTS_INTEGRATION_ROADMAP.md
  Remove-Item docs/master_implementation_plan.md
  ```

- [ ] **Check for broken links in other docs**
  - [ ] Search for references to deleted files
  - [ ] Update any cross-references

### Task 4.2: Update Main README.md

- [ ] **Add JVE section to README**
  ```markdown
  ## Voice Engine
  
  Jester uses the Lean Jester Voice Engine (JVE) for:
  - Text-to-speech synthesis (TTS)
  - Automatic speech recognition (ASR)
  - Voice activity detection (VAD)
  
  See: [JVE Quick Start](docs/jve/JVE_QUICK_START.md)
  ```

- [ ] **Update status section**
  ```markdown
  ### Current Status
  
  - ✅ Phase 0 (Foundation): Complete
  - 🔄 Phase 1 (JVE Integration): In Progress
  - ⏳ Phase 2-9: Planned
  
  See [Current Status Report](docs/jve/JVCE_STATUS_2-15-2026.md)
  ```

- [ ] **Add JVE reference**
  - [ ] Link to JVE_QUICK_START.md
  - [ ] Link to JVE_DETAILED_IMPLEMENTATION.md
  - [ ] Link to current status report

### Task 4.3: Create Phase 0 Completion Summary

- [ ] **Create docs/PHASE_0_COMPLETE.md**
  ```markdown
  # Phase 0 (Foundation) - Completion Summary
  
  **Date:** February 15, 2026
  **Status:** Complete ✅
  
  ### Completed Deliverables
  - [x] Build system (CMake)
  - [x] Core application scaffold
  - [x] DCS-BIOS integration (read-only)
  - [x] Basic UI framework
  - [x] Audio I/O system
  - [x] Conversation framework
  
  ### Known Issues
  - TTS/ASR blocked (will be solved by JVE)
  
  ### Next: Phase 1 - JVE Integration
  See: docs/jve/JVE_DETAILED_IMPLEMENTATION.md
  ```

### Task 4.4: Update QUICKSTART.md

- [ ] **Add JVE section**
  - [ ] Explain JVE briefly
  - [ ] Link to JVE_QUICK_START.md
  - [ ] Note that TTS/ASR now work via JVE

- [ ] **Update build instructions**
  - [ ] Remove references to Piper
  - [ ] Add JVE model download step
  - [ ] Update testing instructions

### Task 4.5: Verify Documentation Consistency

- [ ] **Check all docs reference correct version**
  ```powershell
  grep -r "MASTER_PLAN" docs/
  # Should reference: MASTER_PLAN_JVE_EDITION.md
  ```

- [ ] **Update DOCUMENTATION_INDEX.md**
  - [ ] Remove entries for deleted files
  - [ ] Add entries for new documents
  - [ ] Organize by phase

---

## Phase 5: Git Repository Cleanup (1 day)

### Task 5.1: Create Feature Branch

- [ ] **Create cleanup branch**
  ```powershell
  git checkout -b feature/jve-cleanup
  git config user.name "Developer Name"
  git config user.email "dev@example.com"
  ```

### Task 5.2: Stage Changes

- [ ] **Add deletions**
  ```powershell
  git add -A
  git status  # Verify what's staged
  ```

- [ ] **Verify no unintended changes**
  ```powershell
  git diff --cached --name-status
  # Should show only deletions and updates
  ```

### Task 5.3: Create Commits

- [ ] **Commit code cleanup**
  ```powershell
  git commit -m "Remove broken Piper TTS implementation

  - Delete src/tts/piper_tts_engine.h/cpp
  - Remove ONNX Runtime integration code
  - Remove Piper model download logic
  - Update CMakeLists.txt
  - Simplify conditional compilation"
  ```

- [ ] **Commit test cleanup**
  ```powershell
  git commit -m "Remove obsolete Piper TTS tests

  - Delete test_piper_debug.cpp
  - Delete test_loadvoice.cpp
  - Delete tts_demo.cpp
  - Delete test_text_mode.cpp
  - Add JVE test placeholders"
  ```

- [ ] **Commit documentation cleanup**
  ```powershell
  git commit -m "Remove obsolete documentation and add status report

  - Delete TTS_INTEGRATION_ROADMAP.md
  - Delete master_implementation_plan.md
  - Add JVCE_STATUS_2-15-2026.md
  - Update README.md with JVE info
  - Add PHASE_0_COMPLETE.md
  - Create cleanup checklist"
  ```

### Task 5.4: Push and Create PR

- [ ] **Push feature branch**
  ```powershell
  git push origin feature/jve-cleanup
  ```

- [ ] **Create Pull Request** (on GitHub)
  - [ ] Title: "Phase 0 Cleanup: Remove Piper, Prepare for JVE"
  - [ ] Description: Link to JVCE_STATUS_2-15-2026.md
  - [ ] Request review from team leads

- [ ] **Address review comments**
  - [ ] Make requested changes
  - [ ] Push updates
  - [ ] Mark conversations as resolved

### Task 5.5: Merge to Main

- [ ] **Wait for approval** (1+ reviews)
- [ ] **Merge feature branch**
  ```powershell
  git checkout main
  git pull origin main
  git merge --no-ff feature/jve-cleanup
  git push origin main
  ```

- [ ] **Delete feature branch**
  ```powershell
  git branch -d feature/jve-cleanup
  git push origin --delete feature/jve-cleanup
  ```

---

## Post-Cleanup Verification

### Verification Checklist

- [ ] **Build works clean**
  ```powershell
  Remove-Item -Recurse build/ -Force
  cmake -B build -G "Visual Studio 17 2022" -A x64
  cmake --build build --config Release
  # Should compile without errors in <30 seconds
  ```

- [ ] **Application runs**
  ```powershell
  .\build\bin\JesterVoiceControlSystem.exe
  # Should start and not crash
  ```

- [ ] **Core tests pass**
  ```powershell
  cmake --build build --config Release --target test_miniaudio
  .\build\bin\test_miniaudio.exe
  # Should show audio device enumeration
  ```

- [ ] **No broken references**
  ```powershell
  grep -r "piper\|onnxruntime" CMakeLists.txt
  grep -r "whisper.cpp\|Whisper.cpp" CMakeLists.txt
  # Should return nothing (or only in comments)
  ```

- [ ] **Documentation is consistent**
  - [ ] No broken links
  - [ ] All references updated
  - [ ] JVE info prominent

### File Count Verification

**Before Cleanup:**
- Source files: 25+
- Test files: 13
- Doc files: 30+
- Lines of code: ~15,000

**After Cleanup Target:**
- Source files: 20 (removed Piper TTS)
- Test files: 9 (removed 4 Piper tests)
- Doc files: 25 (removed 2 obsolete, added 3 new)
- Lines of code: ~12,000 (removed ~3,000 lines of dead code)

---

## Sign-Off

### Cleanup Coordinator
- Name: ___________________
- Date: ___________________
- Status: ✅ Complete / ❌ Issues

### Code Review
- Reviewer: ___________________
- Date: ___________________
- Approved: ✅ Yes / ❌ Issues

### Build Verification
- Tester: ___________________
- Date: ___________________
- Status: ✅ Passed / ❌ Failed

### Ready for JVE Integration
- [ ] All cleanup tasks complete
- [ ] Build verification passed
- [ ] Documentation updated
- [ ] Code merged to main
- [ ] **Status: READY FOR PHASE 1 (JVE INTEGRATION)**

---

## Next Phase: JVE Implementation

Once this cleanup is complete, proceed with:

📄 **Follow:** `docs/jve/JVE_DETAILED_IMPLEMENTATION.md`

**Timeline:**
- Day 1: Phonemizer + TTS Engine
- Day 2: ASR Engine + VAD
- Day 3: Integration + Testing

**Result:** Working voice control system for Phase 2 progression

---

**Document Version:** 1.0  
**Created:** February 15, 2026  
**Purpose:** Detailed cleanup action plan before JVE integration

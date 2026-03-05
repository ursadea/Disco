# Disco Flight Assistant - Implementation Plan
**Created:** March 4, 2026  
**Target Agent:** Claude Sonnet 4.5  
**Source:** Disco Status Assessment (3-3-2026)

---

## Overview

This plan addresses the mixed-transition state of the Disco Flight Assistant codebase by consolidating architectures, fixing critical bugs, normalizing naming conventions, and completing feature implementation. The plan is organized into 6 phases with clear priorities and dependencies.

**Execution Principles:**
- Each phase should be completed and validated before moving to the next
- Critical fixes (Phase 1) are prerequisites for all other work
- Architectural consolidation (Phase 2) enables clean feature development
- Testing should be integrated throughout, not deferred to end

---

## Phase 1: Critical Bug Fixes and Dependency Cleanup
**Priority:** CRITICAL  
**Estimated Complexity:** Low-Medium  
**Dependencies:** None

### Objectives
Fix issues that prevent correct operation and cause build/link failures.

### Tasks

#### 1.1 Fix F4EModule Initialization Bug
**Issue:** Constructor is defaulted and never calls initialization methods, leaving control/weapon/checklist vectors empty.

**Actions:**
- Modify `F4EModule` constructor to call `InitializeControls()`, `InitializeWeapons()`, `InitializeChecklists()`
- Verify initialization happens before any module usage
- Update unit tests to validate non-empty control/weapon/checklist availability
- Test that direct control mode can access F-4E controls after fix

**Validation:**
- All F4EModule unit tests pass
- Controls/weapons/checklists are populated at runtime
- No segfaults or null reference errors in control lookup

#### 1.2 Fix Target Dependency Coupling
**Issue:** `disco_core` pulls optional dependencies into all consumers, breaking unrelated demos/tests.

**Actions:**
- Audit `disco_core` CMakeLists.txt for leaked optional dependencies
- Create separate interface libraries for optional subsystems (e.g., `disco_voice`, `disco_ui`)
- Update demo/test targets to explicitly link only required dependencies
- Ensure `disco_core` contains only fundamental app lifecycle components

**Validation:**
- All test targets build successfully
- Demo executables link without unresolved externals
- Optional features (voice, UI) can be disabled without breaking core builds

#### 1.3 Fix Legacy Test/Demo Link Errors
**Issue:** Some targets compile against legacy `src/sequences` headers while linking modern `disco_core` objects.

**Actions:**
- Identify all test/demo targets with sequence-related link errors
- Update includes to use modern `src/sequencing` headers
- Remove or archive non-functional demo/test targets
- Document which demos/tests are maintained vs deprecated

**Validation:**
- All maintained test targets build and link cleanly
- No unresolved external symbol errors
- Deprecated targets moved to `archive/` or removed

---

## Phase 2: Architectural Consolidation
**Priority:** HIGH  
**Estimated Complexity:** Medium-High  
**Dependencies:** Phase 1 complete

### Objectives
Eliminate duplicate implementations and establish canonical subsystem paths.

### Tasks

#### 2.1 Consolidate Sequencing/Checklist Engines
**Issue:** Dual implementations (`src/sequencing` vs `src/sequences`) causing drift and inconsistency.

**Actions:**
- Keep: `src/sequencing` (modern ChecklistDefinition, SequenceDefinition, ChecklistManager)
- Retire: `src/sequences` (legacy engine)
- Migrate any missing functionality from legacy to modern engine
- Update all references to use modern engine exclusively
- Move legacy code to `archive/sequences_legacy/` for reference

**Validation:**
- Only `src/sequencing` exists in active source tree
- All checklist/sequence tests pass with modern engine
- No build references to old `src/sequences` paths

#### 2.2 Consolidate DCS Integration Stack
**Issue:** Dual DCS paths (old DCSConnection/Manager/State vs new DiscoExportInterface/CommandTable).

**Actions:**
- Choose canonical approach: **DiscoExportInterface + DiscoCommandTable** (JSON telemetry + CLICK commands)
- Migrate any missing functionality from old DCS stack
- Update all consumers to use DiscoExportInterface
- Retire DCSConnection/DCSManager/DCSState or move to archive
- Ensure single UDP communication path

**Validation:**
- Single, coherent DCS integration layer
- All DCS communication uses DiscoExportInterface
- Connection state, heartbeat, command sending all functional
- No legacy DCS code in active paths

#### 2.3 Consolidate Intent/Conversation Stack
**Issue:** Dual intent stacks (PatternMatcher + IntentResolver vs PhraseResolver + IntentPipeline).

**Actions:**
- Evaluate which stack is more complete and flexible
- Recommended: **IntentPipeline + PhraseResolver** (appears more modern)
- Migrate missing pattern-based capabilities if needed
- Establish single canonical intent resolution path
- Update conversation manager to use canonical stack exclusively

**Validation:**
- Single intent processing pipeline
- Pattern/phrase data loads correctly
- Intent dispatch to modes/sequences/checklists works end-to-end
- No parallel/competing intent resolution code

#### 2.4 Consolidate Voice/ASR/TTS Stack
**Issue:** Multiple voice architectures (voice_manager + DiscoASR/TTS vs separate ASR/TTS managers).

**Actions:**
- Keep: `src/audio/voice_manager.*` wrapping `voice_engine` (DiscoASR/DiscoTTS)
- Retire: Separate `src/asr` and `src/tts` manager paths
- Ensure voice_manager is sole interface for ASR/TTS
- Remove or integrate mock engines into voice_manager for testing

**Validation:**
- Single voice interface throughout codebase
- ASR capture → transcript → intent works end-to-end
- TTS request → audio playback works
- No parallel voice architecture code

---

## Phase 3: Naming and Consistency Normalization
**Priority:** MEDIUM  
**Estimated Complexity:** Low-Medium  
**Dependencies:** Phase 2 complete

### Objectives
Establish consistent naming conventions and eliminate legacy product references.

### Tasks

#### 3.1 Normalize Product Naming
**Issue:** "Jester" strings still present; "Disco" is current product name.

**Actions:**
- Global search/replace in all source files: `Jester` → `Disco`
- Update log messages, help strings, config keys, documentation
- Update dependency script comments
- Ensure consistency in user-facing strings

**Validation:**
- No "Jester" references in active codebase (except historical docs)
- All user-facing text says "Disco"
- Config files use disco_* naming

#### 3.2 Normalize Macro Naming
**Issue:** Mix of `DISCO_*` and `JESTER_*` macro guards.

**Actions:**
- Standardize on `DISCO_*` prefix for all feature/build macros
- Update CMakeLists.txt to define only DISCO_* macros
- Update all C++ header guards and conditional compilation to use DISCO_*
- Remove or rename JESTER_* macros

**Validation:**
- No JESTER_* macros in active code
- All feature flags use DISCO_* naming
- Build configuration consistent

#### 3.3 Align Intent/Control/Action Naming Contract
**Issue:** Naming mismatches between intent control IDs, aircraft control names, and command table action names.

**Actions:**
- Create naming convention specification document
- Audit all three layers for naming inconsistencies
- Align intent resource IDs with aircraft control catalog names
- Align aircraft controls with DCS command table action identifiers
- Create validation tests to detect future mismatches

**Validation:**
- All intent → control → DCS action chains work without lookup failures
- Naming convention documented
- Automated tests catch naming violations

---

## Phase 4: Complete Core Modes (Partially Implemented)
**Priority:** HIGH  
**Estimated Complexity:** Medium-High  
**Dependencies:** Phases 1-3 complete

### Objectives
Complete the three partially implemented modes to production quality.

### Tasks

#### 4.1 Complete Mode 1: Direct Pilot Control
**Current Status:** Partial to mostly implemented

**Actions:**
- Fix control normalization/mapping mismatches identified in status
- Ensure all intent flows guarantee DCS click send (not just validation)
- Expand aircraft control catalog consistency (especially F-4E)
- Add comprehensive integration tests for direct control paths
- Validate against full F-4E control surface

**Validation:**
- All documented F-4E controls accessible via voice
- Intent → control → DCS click reliable for 100% of catalog
- Integration tests cover major control categories (flight, weapons, systems)

#### 4.2 Complete Mode 2: Pilot Semi-Automation
**Current Status:** Partial

**Actions:**
- Complete sequence execution to DCS (full click dispatch, remove commented code)
- Wire in all sequence data in modern JSON format
- Implement sequence progress feedback to UI/voice
- Add sequence abort/pause/resume capabilities
- Create integration tests for multi-step sequences

**Validation:**
- Sequences execute full click chains to DCS
- Progress/completion feedback works
- User can abort/pause sequences mid-execution
- All documented sequences functional

#### 4.3 Complete Mode 7: Interactive Checklists
**Current Status:** Partial and actively implemented

**Actions:**
- Complete checklist data migration to modern format
- Finalize triggering and naming consistency
- Fully integrate UI checklist state visualization
- Implement robust acknowledgment flow ("check", "next", "skip")
- Add checklist progress persistence across sessions
- Create comprehensive checklist integration tests

**Validation:**
- All documented checklists load and execute
- UI shows current checklist state accurately
- Voice acknowledgment flow works reliably
- Progress persists across app restarts

---

## Phase 5: Implement Information and Detection Systems
**Priority:** MEDIUM  
**Estimated Complexity:** Medium-High  
**Dependencies:** Phase 4 complete

### Objectives
Build out situational awareness and safety systems.

### Tasks

#### 5.1 Implement Mode 3: Information Mode
**Current Status:** Minimal/placeholder

**Actions:**
- Design query intent routing and response generation system
- Implement DCS export data → aircraft state info mapping
- Create response templates for common queries (fuel, speed, altitude, weapons, etc.)
- Build dynamic state query layer
- Implement TTS response generation for information requests
- Add caching for frequently requested data

**Validation:**
- All documented query types return accurate data
- Responses based on live DCS export telemetry
- Information mode doesn't interfere with active control modes

#### 5.2 Implement AI Monitor Detection Systems
**Current Status:** Scaffolded with placeholders

**Actions:**
- Implement emergency detection (fire, hydraulic failure, ejection situations)
- Implement tactical detection (missile launch, radar lock, threats)
- Define safety gates for command execution during emergencies
- Create priority interrupt system for critical warnings
- Implement TTS warning callouts
- Build comprehensive detection unit tests

**Validation:**
- Emergency conditions correctly detected from DCS telemetry
- Tactical threats identified and announced
- Safety gates prevent dangerous commands during emergencies
- Detection tests cover major emergency/threat scenarios

---

## Phase 6: Implement Advanced Modes and Polish
**Priority:** LOW-MEDIUM  
**Estimated Complexity:** High  
**Dependencies:** Phases 1-5 complete

### Objectives
Implement remaining modes and final user experience features.

### Tasks

#### 6.1 Implement Mode 4: Educational Mode
**Current Status:** Not implemented

**Actions:**
- Design educational session manager with state machine
- Implement stepwise tutorial flow engine
- Create lesson plans and training sequences
- Add "next", "repeat", "go on" command handling
- Integrate with information mode for explanations
- Build progress tracking system

**Validation:**
- Tutorial sessions can be started, paused, resumed
- Stepwise instruction flow works
- User can navigate lessons with voice commands

#### 6.2 Implement Mode 5: Direct WSO/RIO Control
**Current Status:** Not implemented

**Actions:**
- Create WSO/RIO mode controller
- Implement F-14 RIO module (equivalent to F4EModule depth)
- Build backseat-specific control catalog
- Implement radar, weapons, navigation controls
- Create WSO/RIO control tests

**Validation:**
- WSO/RIO controls accessible via dedicated mode
- F-14 backseat operations functional
- Mode switching between pilot/WSO works

#### 6.3 Implement Mode 6: WSO/RIO Task Automation
**Current Status:** Not implemented

**Actions:**
- Create tactical automation sequence definitions
- Implement confirm/progress/release confirmation flows
- Build WSO-specific automation routines (radar scans, weapon delivery, etc.)
- Add progress feedback and abort handling
- Create tactical automation tests

**Validation:**
- Tactical automation sequences execute reliably
- Confirmation prompts work correctly
- User can monitor and control automation progress

#### 6.4 Implement Mode 8: Banter Overlay
**Current Status:** Config exists, no implementation

**Actions:**
- Design banter context engine (situation awareness)
- Create banter scheduler with appropriate timing
- Build banter phrase library with context tags
- Implement volume/enablement controls
- Ensure banter doesn't interfere with critical communications
- Add banter configuration tests

**Validation:**
- Contextually appropriate banter plays during flight
- Volume controls work correctly
- Banter can be enabled/disabled
- No interference with commands/warnings

#### 6.5 Final Integration and End-to-End Testing
**Actions:**
- Create comprehensive end-to-end acceptance tests
- Test all modes in combination
- Validate mode transitions
- Perform full DCS integration testing
- Load testing with complex scenarios
- Performance profiling and optimization
- User acceptance testing

**Validation:**
- All modes work correctly in isolation and combination
- No regression from earlier phases
- Performance meets targets
- Production-ready quality

---

## Testing Strategy

### Continuous Testing (All Phases)
- Run existing unit tests after each task completion
- Add new unit tests for each new feature/fix
- Maintain minimum 80% code coverage for new code

### Integration Testing (Phases 4-6)
- Create integration test suite for each mode
- Test mode transitions and interactions
- Validate full intent → execution → feedback loops

### End-to-End Testing (Phase 6)
- Simulate realistic flight scenarios
- Test all modes in DCS environment
- Validate voice interaction quality
- Performance and stress testing

---

## Risk Management

### High-Risk Areas
1. **Architectural consolidation** (Phase 2): Risk of breaking existing functionality
   - Mitigation: Extensive testing after each consolidation step
   
2. **F-14 RIO module development** (Phase 6.2): No existing reference implementation
   - Mitigation: Start with minimal viable implementation, iterate

3. **AI detection systems** (Phase 5.2): Complex telemetry interpretation
   - Mitigation: Start with simple detection rules, add sophistication incrementally

### Dependency Risks
- External dependencies (wxWidgets, voice_engine, DCS export format changes)
- Mitigation: Version pinning, abstraction layers, graceful degradation

---

## Success Criteria

### Phase 1
- Zero build/link errors
- All maintained tests pass
- F4EModule controls populated

### Phase 2
- Single implementation path for each major subsystem
- No duplicate architecture code in active tree
- All integration points use canonical subsystems

### Phase 3
- Zero "Jester" references
- All macros use DISCO_* naming
- Intent/control/action naming validated by tests

### Phase 4
- Modes 1, 2, 7 fully functional in DCS environment
- User can complete missions using these modes
- Reliable voice interaction

### Phase 5
- Information queries return accurate live data
- Emergency/tactical detection works in real scenarios
- Safety systems prevent dangerous actions

### Phase 6
- All 8 modes implemented and functional
- Production-ready quality
- Comprehensive test coverage
- Documentation complete

---

## Deliverables by Phase

### Phase 1
- Fixed F4EModule with initialization
- Clean dependency structure
- All tests building and passing

### Phase 2
- Single sequencing engine (src/sequencing)
- Single DCS integration layer (DiscoExportInterface)
- Single intent pipeline
- Single voice stack

### Phase 3
- Consistent DISCO_* naming throughout
- Aligned naming convention documentation
- Validation tests for naming compliance

### Phase 4
- Production-ready Modes 1, 2, 7
- Complete integration test suite
- User documentation for core modes

### Phase 5
- Functional information query system
- AI safety/detection systems operational
- Enhanced situational awareness

### Phase 6
- All 8 modes implemented
- Complete feature set
- Production release candidate

---

## Estimated Timeline

**Note:** Timeline estimates assume dedicated AI agent work with good reasoning capability.

- **Phase 1:** 2-3 days (critical fixes, high priority)
- **Phase 2:** 5-7 days (architectural work, high complexity)
- **Phase 3:** 2-3 days (systematic but straightforward)
- **Phase 4:** 7-10 days (feature completion, testing)
- **Phase 5:** 5-7 days (new systems, moderate complexity)
- **Phase 6:** 10-14 days (new modes, polish, final testing)

**Total Estimated Duration:** 31-44 days

---

## Execution Notes for AI Agent

1. **Start each phase with a fresh understanding** of the current codebase state
2. **Validate after each task** - don't accumulate unverified changes
3. **Document decisions and tradeoffs** as you work
4. **Ask for clarification** if requirements are ambiguous
5. **Prioritize working software** over perfect architecture
6. **Keep commits atomic** and well-described
7. **Update tests first** when fixing bugs (TDD approach where practical)
8. **Preserve backward compatibility** in data formats when possible
9. **Create migration scripts** when breaking changes are necessary
10. **Maintain the build** - never leave it broken between tasks

---

## Appendix: Key Files and Locations

### Core Files
- Main entry: `src/core/main.cpp`
- App lifecycle: `src/core/Application.*`
- Config: `src/core/Config.*`

### Subsystems to Consolidate
- Keep: `src/sequencing/` → Retire: `src/sequences/`
- Keep: `src/dcs/DiscoExportInterface.*` → Retire: `src/dcs/DCSConnection.*`, `DCSManager.*`
- Keep: `src/audio/voice_manager.*` → Retire: `src/asr/`, `src/tts/`
- Keep: `src/conversation/IntentPipeline.*` → Evaluate: `PatternMatcher.*`

### Data Files
- Intents: `data/intents/*.json`
- Patterns: `data/patterns/*.json`
- Command table: `data/F4E_CommandTable.json`
- Checklists/Sequences: `data/checklists/`, `data/sequences/`

### Tests
- Unit tests: `tests/unit/`
- Integration tests: `tests/integration/` (to be created)
- Demos: `demos/` (consolidate/clean)

---

**End of Implementation Plan**

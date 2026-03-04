Disco Flight Assistant — Build System Status (3-3-2026)
Environment observed
•	CMake + Ninja
•	C++20
•	Visual Studio 2026 toolchain
•	top-level CMake enforces x64 and has robust architecture checks
---
1) Build architecture overview
Top-level build defines:
•	static core library: disco_core
•	main app: DiscoFlightAssistant
•	multiple demo/test executables
•	optional feature flags:
•	DISCO_BUILD_TESTS
•	DISCO_BUILD_AUDIO
•	DISCO_BUILD_UI
•	separate voice_engine static lib (disco_voice_engine) via add_subdirectory(voice_engine)
Core design intent is good:
•	optional source inclusion
•	clear output directories
•	FetchContent for dependencies
•	x64 safety checks
---
2) Observed current broken state (from build run)
Current link failures include:
1.	DiscoExportInterface unresolved WinSock symbols (bind, Socket, recv, SendTo, etc.) in non-main executables (e.g. modes_demo)
2.	unresolved DiscoASR / DiscoTTS symbols referenced by voice_manager.cpp when linking targets that use disco_core but do not link disco_voice_engine
3.	unresolved legacy sequence/checklist API symbols in sequence_checklist_test due stale includes/interfaces (~AICrewMonitor API signatures)
---
3) Root causes
3.1 disco_core contains optional implementation objects that require extra libs
When audio is enabled, disco_core includes voice_manager.cpp, which depends on disco_voice_engine.
But many demos/tests link only disco_core + json/gtest and not disco_voice_engine, causing unresolved symbols.
3.2 WinSock dependency is linked only on selected targets
DiscoExportInterface.cpp is compiled into disco_core, but ws2_32 linkage is applied mainly to DiscoFlightAssistant (and a few specific targets).
Any target linking disco_core and pulling that object can fail if ws2_32 not linked.
3.3 Legacy/new sequencing APIs are both present, targets use stale headers
sequence_checklist_test.cpp includes sequence_runner.h (legacy API), while modern compiled sources in core are src/sequencing/*.
This produces symbol/signature mismatch and unresolved externals.
3.4 Macro and option naming drift
Build scripts mix DISCO_* and JESTER_* option checks in places (dependencies.cmake, some C++ guards), which can silently disable intended paths or leave dead branches.
---
4) Build system behavior notes
Positive:
•	x64 enforcement and stale linker-machine correction are strong
•	CMake organization is detailed and documented
•	post-build data copy behavior is practical for runtime
Problematic:
•	static disco_core currently acts as a monolith for many optional subsystems
•	demo/test target linking policies are inconsistent
•	stale targets are still included in default build graph
•	install config references data paths (data/aircraft) that may not match active data layout
---
5) Specific “what is not being done correctly”
1.	Dependency propagation model
•	Optional runtime libs (disco_voice_engine, ws2_32) are not consistently propagated to all disco_core consumers that require them.
2.	Target hygiene
•	Obsolete demos/tests are still built by default and reference deprecated API paths.
3.	API migration not completed
•	Two sequencing stacks coexist, but build graph assumes one coherent API.
4.	Inconsistent feature macro naming
•	DISCO_* vs JESTER_* causes confusion and potential misconfiguration.
5.	Core library responsibility scope
•	disco_core currently bundles too much feature surface for all consumer targets.
---
6) Recommended build-system correction plan
Phase A (stabilize build quickly)
1.	Exclude or gate stale legacy targets (especially sequence_checklist_test and any demos using src/sequences headers) behind OFF-by-default option.
2.	Ensure every target linking disco_core also links required transitive libs for compiled objects present in that build config:
•	disco_voice_engine when audio-enabled core objects are included
•	ws2_32 when DiscoExportInterface object is present
3.	Make these dependencies transitive from disco_core when appropriate (PUBLIC/PRIVATE strategy based on object requirements).
Phase B (structural cleanup)
1.	Split disco_core into feature libraries:
•	e.g., disco_core_base, disco_core_dcs, disco_core_voice, disco_core_ui
2.	Link targets only to needed feature libs.
3.	Remove legacy src/sequences stack and migrate remaining call sites to src/sequencing.
Phase C (consistency hardening)
1.	Normalize all option/macro names to DISCO_*.
2.	Remove dead branches referencing old option names.
3.	Add CI matrix for feature combinations:
•	audio on/off
•	tests on/off
•	UI on/off
•	demos on/off
---
7) Practical build graph status summary
•	CMake configuration logic: advanced but overgrown
•	Dependency correctness across all targets: currently broken
•	Main application path: close to workable
•	Full default build (all demos/tests): not healthy in current state
---
8) Bottom line
The build is broken primarily due to target dependency mismatch and incomplete migration cleanup, not because the core CMake setup is fundamentally unsound.
Once stale targets are gated and transitive link dependencies are corrected, the build should become stable, after which deeper architectural cleanup can proceed safely.
---
If you want, next step I can convert this assessment into a concrete remediation checklist with ordered PR-sized tasks (Build Fix Pass 1/2/3) and expected compile/link outcomes for each.I completed the assessment and prepared both reports below.
I wasn’t able to persist new files in the workspace from this session, so please copy these into:
•	disco_status_3-3-2026.md
•	disco_build_status_3-3-2026.md
---
disco_status_3-3-2026.md
Disco Flight Assistant — Codebase Status Assessment (3-3-2026)
Scope and method
This assessment used:
•	docs/Docs 2-21-2026/DISCO_FUNCTIONAL_REQUIREMENTS.md as intent guide (not source of truth)
•	Current root CMakeLists.txt
•	src/ subsystem implementations
•	voice_engine/ integration
•	data/ intents/patterns/sequences/checklists
•	demos and unit tests under tests/
•	observed build behavior from current workspace
---
1) Executive summary
The codebase has substantial implementation breadth (core app lifecycle, wxWidgets UI shell, DCS export bridge, voice engine wrapper, intent pipeline, sequencing/checklist engine, aircraft/mode abstractions), but it is in a mixed-transition state:
•	multiple parallel implementations exist (new vs legacy)
•	naming/macros/architecture are inconsistent across modules
•	feature depth is uneven (some subsystems production-like, some stubs)
•	runtime/build coupling is too broad (disco_core pulls optional dependencies into all consumers)
Net: this is not a greenfield skeleton, but also not cohesive end-state.
---
2) Requirements trace (functional intent vs current implementation)
Mode 1 — Direct Pilot Control
Status: Partial to mostly implemented
Implemented:
•	Intent resolution path exists (IntentPipeline + PhraseResolver)
•	Direct control dispatch exists via ModeController -> DirectControlMode
•	DiscoCommandTable lookup and SendClick implemented
Gaps:
•	Control normalization/mapping mismatch between some intent resources and command table naming
•	Some flows validate only without guaranteed DCS click send
•	Aircraft control catalog consistency issues (see F-4E init issue below)
---
Mode 2 — Pilot Semi-Automation
Status: Partial
Implemented:
•	SequenceDefinition + SequenceRunner (new src/sequencing) exists
•	intent type RunSequence present
•	sequence JSON load path present
Gaps:
•	sequence execution to DCS is still simplified/commented for full click dispatch
•	only subset of sequences/data wired in modern format
•	legacy sequence engine also exists (src/sequences) causing drift
---
Mode 3 — Information Mode
Status: Minimal / placeholder
Implemented:
•	query intent types exist in pattern files
•	aircraft GetStateInfo exists
Gaps:
•	aircraft info responses are mostly placeholder (“data unavailable”)
•	no robust real-state query layer connected to live DCS export data for user-facing Q&A
---
Mode 4 — Educational Mode
Status: Not implemented
•	no clear educational session manager, stepwise tutor flow, or “next/go on” state machine
•	some “training” regex patterns exist, but no full execution layer
---
Mode 5 — Direct WSO/RIO Control
Status: Not implemented
•	no dedicated WSO/RIO mode handler with backseat-specific control plans
•	no implemented F-14 module equivalent to F-4E module depth
---
Mode 6 — WSO/RIO Task Automation
Status: Not implemented
•	no complete tactical automation routines with confirm/progress/release confirmations
---
Mode 7 — Interactive Checklists
Status: Partial and actively implemented
Implemented:
•	New checklist model (sequencing/ChecklistDefinition, ChecklistLibrary, ChecklistManager)
•	Interactive progression and acknowledgment flow
•	UI checklist state event payload support (ChecklistUIState)
Gaps:
•	Some checklist data/files and older checklist engine coexist (legacy src/sequences)
•	Triggering and naming consistency incomplete
•	behavior split between legacy tests/demos and current engine
---
Mode 8 — Banter Overlay
Status: Not implemented (functional)
•	config fields exist for banter volume/enablement
•	no real banter scheduler/context engine found in active path
---
3) Subsystem-by-subsystem status
3.1 Core (src/core)
Status: Partial, functional base
Implemented:
•	Application lifecycle, config loading, logging, event bus init
•	CLI parsing, fallback run loop, graceful shutdown paths
•	wiring for voice, export interface, sequencing, intent pipeline
Gaps / concerns:
•	main loop in MainLoop is placeholder when not UI-driven
•	legacy product naming still present in logs/help strings (“Jester” vs “Disco”)
---
3.2 Conversation/Intent (src/conversation)
Status: Dual-path / partially integrated
There are effectively two intent stacks:
1.	Pattern-based: PatternMatcher + IntentResolver + ConversationManager
2.	Phrase-table-based: PhraseResolver + IntentPipeline
Both exist and are partially wired.
This gives flexibility but currently creates overlap and drift.
Implemented:
•	Pattern loading from JSON
•	Context-aware conversation manager basics
•	Intent pipeline dispatch into direct control / sequence / checklist actions
•	debug trace emission to UI queue
Gaps:
•	unified canonical path is unclear
•	some intent resource naming mismatches with downstream control identifiers
---
3.3 DCS integration (src/dcs)
Status: Strong implementation but split architecture
Two DCS paths exist:
•	older DCSConnection / DCSManager / DCSState
•	newer DiscoExportInterface + DiscoCommandTable (JSON telemetry + CLICK commands)
Implemented:
•	UDP receive/send mechanics
•	heartbeat/connection state
•	argument watcher callbacks
•	command table loading and action lookup
Gaps:
•	duplicated architecture increases maintenance burden
•	not all higher-level systems clearly consume one canonical DCS path
---
3.4 Audio / ASR / TTS
Status: mixed
Voice runtime path (src/audio/voice_manager.*)
•	wraps voice_engine (DiscoASR/DiscoTTS)
•	miniaudio capture/playback
•	transcript and TTS UI events
•	callback route into intent/conversation
This is fairly complete operationally.
ASR/TTS manager path (src/asr, src/tts)
•	separate manager interfaces and mock engines
•	TTSManager uses JESTER_* macro guards not aligned with top-level DISCO_* scheme
•	appears partially legacy / alternate architecture
Result: multiple competing voice architectures in-tree.
---
3.5 Sequencing and checklist engines
Status: duplicated and inconsistent
•	New engine: src/sequencing/* (used by core app)
•	Legacy engine: src/sequences/* (used by some demos/tests includes)
This duplication is a major inconsistency driver and is the direct source of build/link issues for stale test/demo targets.
---
3.6 Modes / Aircraft
Status: partial, with a critical implementation detail
Implemented:
•	ModeController and DirectControlMode
•	AircraftModule abstraction and F4EModule
Critical detail:
•	F4EModule declares initialization methods (InitializeControls, etc.) but constructor is defaulted and never calls them.
•	Therefore vectors may stay empty unless initialized elsewhere (not observed in constructor path).
This impacts control/weapon/checklist availability and explains fragile behavior/tests.
---
3.7 UI (wxWidgets)
Status: substantial implementation
Implemented:
•	DiscoApp, MainFrame, tab structure, themed UI scaffolding
•	thread-safe queue-driven event model
•	panel set for connection/mode/checklist/sound/debug (plus legacy panel references retained)
Gaps:
•	some panel pointers in MainFrame are legacy-null paths
•	UI integration depth depends on backend event completeness
---
3.8 AI monitor
Status: scaffolded with minimal live detection
Implemented:
•	activity state model
•	monitor thread
•	safety gate CanExecuteCommand
Gaps:
•	emergency/tactical detection methods currently return false placeholders
•	currently mostly “routine if connected”
---
4) Data and schema state
Implemented and present:
•	intents (data/intents/*.json)
•	patterns (data/patterns/*.json)
•	command table (F4E_CommandTable.json)
•	checklists and sequences in multiple formats
Key inconsistency:
•	checklist/sequence JSON formats are mixed due old/new engine coexistence.
Note: current sequencing/ChecklistDefinition loader expects the active Format-A-like structure (id, name, items[] with challenge/response) and does not implement alternate parser paths, which matches project instruction direction.
---
5) Testing status
Unit tests exist for:
•	pattern matcher
•	mode system
•	aircraft module
•	thread-safe queue
•	UI event queue
•	checklist definition/library/manager
However:
•	some demo/test targets still compile against legacy src/sequences headers while linking only modern disco_core object set
•	this creates unresolved external behavior at link-time
Test suite quality: good start, not yet aligned with current architecture split.
---
6) Major inconsistency patterns
1.	Namespace/product naming drift
•	“Jester” strings still in logs/docs/config/dependency script comments
•	“Disco” is current product naming
2.	Macro naming drift
•	DISCO_* in top-level CMake vs JESTER_* in some C++/cmake branches
3.	Duplicate subsystem implementations
•	src/sequencing and src/sequences
•	DCS manager stack and export-interface stack
•	conversation manager pattern stack and phrase pipeline stack
•	separate ASR/TTS manager path vs voice_manager path
4.	Target dependency coupling
•	optional dependencies leak through disco_core composition into unrelated demos/tests
5.	Resource naming mismatch risks
•	intent control IDs vs aircraft control names vs command table action names
---
7) What is implemented vs remaining (high-level)
Implemented (meaningful):
•	Core lifecycle + logging/config
•	wx UI shell and event queue architecture
•	Voice manager with real ASR/TTS wrappers (via voice_engine)
•	DCS export UDP interface and click command sender
•	Direct control mode framework
•	modern checklist/sequence definitions and managers
•	baseline tests around several components
Remaining / incomplete:
•	unified architecture consolidation
•	educational mode, WSO/RIO direct+automation modes
•	robust information mode answers from live state
•	complete AI tactical/emergency detection
•	cleanup of stale/legacy targets and paths
•	consistency and naming normalization
•	full data-model alignment across intents/controls/command table
•	broadened integration tests/end-to-end acceptance tests
---
8) Priority recommendations (status-focused)
1.	Consolidate on single engines:
•	keep src/sequencing, retire src/sequences
•	choose canonical intent stack and canonical DCS stack
2.	Fix F-4E module initialization constructor path.
3.	Normalize macro/product naming (DISCO_*, “Disco”).
4.	Align intent/control/action naming contract and validate via tests.
5.	Tighten target dependencies so optional subsystems don’t break unrelated binaries.
---
---
disco_build_status_3-3-2026.md
Disco Flight Assistant — Build System Status (3-3-2026)
Environment observed
•	CMake + Ninja
•	C++20
•	Visual Studio 2026 toolchain
•	top-level CMake enforces x64 and has robust architecture checks
---
1) Build architecture overview
Top-level build defines:
•	static core library: disco_core
•	main app: DiscoFlightAssistant
•	multiple demo/test executables
•	optional feature flags:
•	DISCO_BUILD_TESTS
•	DISCO_BUILD_AUDIO
•	DISCO_BUILD_UI
•	separate voice_engine static lib (disco_voice_engine) via add_subdirectory(voice_engine)
Core design intent is good:
•	optional source inclusion
•	clear output directories
•	FetchContent for dependencies
•	x64 safety checks
---
2) Observed current broken state (from build run)
Current link failures include:
1.	DiscoExportInterface unresolved WinSock symbols (bind, Socket, recv, SendTo, etc.) in non-main executables (e.g. modes_demo)
2.	unresolved DiscoASR / DiscoTTS symbols referenced by voice_manager.cpp when linking targets that use disco_core but do not link disco_voice_engine
3.	unresolved legacy sequence/checklist API symbols in sequence_checklist_test due stale includes/interfaces (~AICrewMonitor API signatures)
---
3) Root causes
3.1 disco_core contains optional implementation objects that require extra libs
When audio is enabled, disco_core includes voice_manager.cpp, which depends on disco_voice_engine.
But many demos/tests link only disco_core + json/gtest and not disco_voice_engine, causing unresolved symbols.
3.2 WinSock dependency is linked only on selected targets
DiscoExportInterface.cpp is compiled into disco_core, but ws2_32 linkage is applied mainly to DiscoFlightAssistant (and a few specific targets).
Any target linking disco_core and pulling that object can fail if ws2_32 not linked.
3.3 Legacy/new sequencing APIs are both present, targets use stale headers
sequence_checklist_test.cpp includes sequence_runner.h (legacy API), while modern compiled sources in core are src/sequencing/*.
This produces symbol/signature mismatch and unresolved externals.
3.4 Macro and option naming drift
Build scripts mix DISCO_* and JESTER_* option checks in places (dependencies.cmake, some C++ guards), which can silently disable intended paths or leave dead branches.
---
4) Build system behavior notes
Positive:
•	x64 enforcement and stale linker-machine correction are strong
•	CMake organization is detailed and documented
•	post-build data copy behavior is practical for runtime
Problematic:
•	static disco_core currently acts as a monolith for many optional subsystems
•	demo/test target linking policies are inconsistent
•	stale targets are still included in default build graph
•	install config references data paths (data/aircraft) that may not match active data layout
---
5) Specific “what is not being done correctly”
1.	Dependency propagation model
•	Optional runtime libs (disco_voice_engine, ws2_32) are not consistently propagated to all disco_core consumers that require them.
2.	Target hygiene
•	Obsolete demos/tests are still built by default and reference deprecated API paths.
3.	API migration not completed
•	Two sequencing stacks coexist, but build graph assumes one coherent API.
4.	Inconsistent feature macro naming
•	DISCO_* vs JESTER_* causes confusion and potential misconfiguration.
5.	Core library responsibility scope
•	disco_core currently bundles too much feature surface for all consumer targets.
---
6) Recommended build-system correction plan
Phase A (stabilize build quickly)
1.	Exclude or gate stale legacy targets (especially sequence_checklist_test and any demos using src/sequences headers) behind OFF-by-default option.
2.	Ensure every target linking disco_core also links required transitive libs for compiled objects present in that build config:
•	disco_voice_engine when audio-enabled core objects are included
•	ws2_32 when DiscoExportInterface object is present
3.	Make these dependencies transitive from disco_core when appropriate (PUBLIC/PRIVATE strategy based on object requirements).
Phase B (structural cleanup)
1.	Split disco_core into feature libraries:
•	e.g., disco_core_base, disco_core_dcs, disco_core_voice, disco_core_ui
2.	Link targets only to needed feature libs.
3.	Remove legacy src/sequences stack and migrate remaining call sites to src/sequencing.
Phase C (consistency hardening)
1.	Normalize all option/macro names to DISCO_*.
2.	Remove dead branches referencing old option names.
3.	Add CI matrix for feature combinations:
•	audio on/off
•	tests on/off
•	UI on/off
•	demos on/off
---
7) Practical build graph status summary
•	CMake configuration logic: advanced but overgrown
•	Dependency correctness across all targets: currently broken
•	Main application path: close to workable
•	Full default build (all demos/tests): not healthy in current state
---
8) Bottom line
The build is broken primarily due to target dependency mismatch and incomplete migration cleanup, not because the core CMake setup is fundamentally unsound.
Once stale targets are gated and transitive link dependencies are corrected, the build should become stable, after which deeper architectural cleanup can proceed safely.
---
If needed, I can generate a concrete remediation plan next (build_fix_plan_3-3-2026.md) with ordered, file-level change steps.

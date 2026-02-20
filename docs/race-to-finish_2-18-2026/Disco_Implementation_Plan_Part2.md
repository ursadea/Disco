**PROJECT DISCO**

DCS World AI Co-Pilot --- Full Implementation Plan

**PART 2 OF 2**

Phases 3--5: Sequences, UI, Installer + Master Timeline

**Table of Contents**

-   Phase 3: Advanced Logic --- Sequences & Checklists

-   Phase 4: UI Design with Nuklear

-   Phase 5: Installer & Packaging with Inno Setup

-   Master 5-Week Execution Timeline

-   Appendix C: Inno Setup Full Script

-   Appendix D: Banter Style Guide

-   Appendix E: Testing & Validation Checklist

**Phase 3: Advanced Logic --- Sequences & Checklists**

Phases 1 and 2 cover single-command interactions: say a thing, do a
thing. Phase 3 handles compound operations: sequences (run a series of
BIOS commands automatically) and checklists (challenge-response voice
interaction). These are the features that elevate the tool from a voice
macro pad to an actual AI co-pilot.

  -----------------------------------------------------------------------
  **🎯 Goal:** User says \'Start the sequence cold start\' -\> system
  executes a 20-step engine startup automatically with spoken commentary.
  User says \'Run landing checklist\' -\> system calls out each item and
  waits for voice confirmation before proceeding.

  -----------------------------------------------------------------------

**3.1 --- The Sequence Engine**

**3.1.1 --- JSON Sequence Definition Format**

Define all sequences in JSON files in data/sequences/. Each step can be
a BIOS command, a TTS utterance, or a delay. This keeps the logic
data-driven and editable without recompiling.

+-----------------------------------------------------------------------+
| {                                                                     |
|                                                                       |
| \"id\": \"cold_start_f4e\",                                           |
|                                                                       |
| \"display_name\": \"F-4E Cold Start\",                                |
|                                                                       |
| \"trigger_phrase\": \"cold start\",                                   |
|                                                                       |
| \"steps\": \[                                                         |
|                                                                       |
| { \"type\": \"tts\", \"text\": \"Starting cold start sequence. Stand  |
| by.\", \"delay_after_ms\": 500 },                                     |
|                                                                       |
| { \"type\": \"bios\", \"id\": \"BATTERY_PWR\", \"value\": 1,          |
| \"delay_after_ms\": 800 },                                            |
|                                                                       |
| { \"type\": \"bios\", \"id\": \"INVERTER_SWITCH\", \"value\": 1,      |
| \"delay_after_ms\": 500 },                                            |
|                                                                       |
| { \"type\": \"tts\", \"text\": \"Battery and inverter online.\",      |
| \"delay_after_ms\": 1500 },                                           |
|                                                                       |
| { \"type\": \"bios\", \"id\": \"FUEL_BOOST_PUMP_FWD\", \"value\": 1,  |
| \"delay_after_ms\": 400 },                                            |
|                                                                       |
| { \"type\": \"bios\", \"id\": \"FUEL_BOOST_PUMP_AFT\", \"value\": 1,  |
| \"delay_after_ms\": 400 },                                            |
|                                                                       |
| { \"type\": \"tts\", \"text\": \"Fuel pumps on. Starting right        |
| engine.\", \"delay_after_ms\": 2000 },                                |
|                                                                       |
| { \"type\": \"bios\", \"id\": \"ENG_START_RIGHT\", \"value\": 1,      |
| \"delay_after_ms\": 8000 },                                           |
|                                                                       |
| { \"type\": \"tts\", \"text\": \"Right engine stabilizing\...\",      |
| \"delay_after_ms\": 5000 },                                           |
|                                                                       |
| { \"type\": \"bios\", \"id\": \"GENERATOR_R\", \"value\": 1,          |
| \"delay_after_ms\": 500 },                                            |
|                                                                       |
| { \"type\": \"tts\", \"text\": \"Right generator online. Left engine  |
| start.\", \"delay_after_ms\": 2000 },                                 |
|                                                                       |
| { \"type\": \"bios\", \"id\": \"ENG_START_LEFT\", \"value\": 1,       |
| \"delay_after_ms\": 8000 },                                           |
|                                                                       |
| { \"type\": \"bios\", \"id\": \"GENERATOR_L\", \"value\": 1,          |
| \"delay_after_ms\": 500 },                                            |
|                                                                       |
| { \"type\": \"tts\", \"text\": \"Both engines running. Cold start     |
| complete.\", \"delay_after_ms\": 0 }                                  |
|                                                                       |
| \]                                                                    |
|                                                                       |
| }                                                                     |
+-----------------------------------------------------------------------+

**3.1.2 --- SequenceRunner Class**

The SequenceRunner executes sequences asynchronously on a dedicated
thread so it does not block the main loop or the UI. It also exposes a
Stop() method so the user can abort a running sequence by voice (e.g.,
\'Abort sequence\').

+-----------------------------------------------------------------------+
| class SequenceRunner {                                                |
|                                                                       |
| public:                                                               |
|                                                                       |
| void LoadSequences(const std::string& dataDir);                       |
|                                                                       |
| bool StartSequence(const std::string& sequenceId);                    |
|                                                                       |
| void Stop(); // Can be called from any thread                         |
|                                                                       |
| bool IsRunning() const { return m_running.load(); }                   |
|                                                                       |
| std::string GetCurrentStepDescription() const;                        |
|                                                                       |
| private:                                                              |
|                                                                       |
| void RunThread(Sequence seq);                                         |
|                                                                       |
| std::unordered_map\<std::string, Sequence\> m_sequences;              |
|                                                                       |
| std::thread m_thread;                                                 |
|                                                                       |
| std::atomic\<bool\> m_running{false};                                 |
|                                                                       |
| std::atomic\<bool\> m_abort{false};                                   |
|                                                                       |
| std::string m_currentStep;                                            |
|                                                                       |
| VoiceManager\* m_voice;                                               |
|                                                                       |
| CommandExecutor\* m_executor;                                         |
|                                                                       |
| };                                                                    |
|                                                                       |
| void SequenceRunner::RunThread(Sequence seq) {                        |
|                                                                       |
| m_running.store(true);                                                |
|                                                                       |
| m_abort.store(false);                                                 |
|                                                                       |
| for (auto& step : seq.steps) {                                        |
|                                                                       |
| if (m_abort.load()) break;                                            |
|                                                                       |
| m_currentStep = step.description();                                   |
|                                                                       |
| if (step.type == \'tts\') m_voice-\>Speak(step.text);                 |
|                                                                       |
| if (step.type == \'bios\') m_executor-\>Send(step.id, step.value);    |
|                                                                       |
| if (step.delay_after_ms \> 0)                                         |
|                                                                       |
| std::this_thread::sleep_for(                                          |
|                                                                       |
| std::chrono::milliseconds(step.delay_after_ms));                      |
|                                                                       |
| }                                                                     |
|                                                                       |
| m_running.store(false);                                               |
|                                                                       |
| }                                                                     |
+-----------------------------------------------------------------------+

**3.2 --- The Checklist Engine (State Machine)**

A checklist is a challenge-response dialog. The system calls out each
item, waits for specific spoken confirmation words, and only advances
when it hears them. This requires a purpose-built state machine --- the
general ASR pipeline is not sufficient on its own.

**3.2.1 --- Checklist State Machine**

+-----------------------------------------------------------------------+
| enum class ChecklistState {                                           |
|                                                                       |
| Idle,                                                                 |
|                                                                       |
| ChallengePlayed, // TTS spoke the challenge, waiting for response     |
|                                                                       |
| ListeningForAnswer, // ASR is hot, watching for keywords              |
|                                                                       |
| ItemComplete, // Correct response heard, advancing                    |
|                                                                       |
| Complete, // All items done                                           |
|                                                                       |
| Aborted // User said \'stop checklist\'                               |
|                                                                       |
| };                                                                    |
|                                                                       |
| struct ChecklistItem {                                                |
|                                                                       |
| std::string challenge; // What TTS speaks: \'Gear?\'                  |
|                                                                       |
| std::vector\<std::string\> valid; // Accepted responses:              |
| \[\'Down\',\'Check\',\'Three Green\'\]                                |
|                                                                       |
| std::string confirmation; // What TTS speaks after success: \'Gear,   |
| down.\'                                                               |
|                                                                       |
| int timeout_sec = 10; // How long to wait before repeating            |
|                                                                       |
| };                                                                    |
+-----------------------------------------------------------------------+

**3.2.2 --- Checklist JSON Format**

+-----------------------------------------------------------------------+
| {                                                                     |
|                                                                       |
| \"id\": \"landing_checklist_f4e\",                                    |
|                                                                       |
| \"display_name\": \"F-4E Landing Checklist\",                         |
|                                                                       |
| \"trigger_phrase\": \"landing checklist\",                            |
|                                                                       |
| \"items\": \[                                                         |
|                                                                       |
| {                                                                     |
|                                                                       |
| \"challenge\": \"Gear?\",                                             |
|                                                                       |
| \"valid_responses\": \[\"Down\", \"Check\", \"Three green\", \"Gear   |
| down\"\],                                                             |
|                                                                       |
| \"confirmation\": \"Gear, down.\",                                    |
|                                                                       |
| \"timeout_sec\": 10                                                   |
|                                                                       |
| },                                                                    |
|                                                                       |
| {                                                                     |
|                                                                       |
| \"challenge\": \"Flaps?\",                                            |
|                                                                       |
| \"valid_responses\": \[\"Full\", \"Down\", \"Check\", \"Flaps         |
| full\"\],                                                             |
|                                                                       |
| \"confirmation\": \"Flaps, full.\",                                   |
|                                                                       |
| \"timeout_sec\": 10                                                   |
|                                                                       |
| },                                                                    |
|                                                                       |
| {                                                                     |
|                                                                       |
| \"challenge\": \"Speed brakes?\",                                     |
|                                                                       |
| \"valid_responses\": \[\"In\", \"Check\", \"Closed\"\],               |
|                                                                       |
| \"confirmation\": \"Speed brakes, in.\",                              |
|                                                                       |
| \"timeout_sec\": 10                                                   |
|                                                                       |
| },                                                                    |
|                                                                       |
| {                                                                     |
|                                                                       |
| \"challenge\": \"Harness?\",                                          |
|                                                                       |
| \"valid_responses\": \[\"Locked\", \"Check\"\],                       |
|                                                                       |
| \"confirmation\": \"Harness, locked.\",                               |
|                                                                       |
| \"timeout_sec\": 10                                                   |
|                                                                       |
| }                                                                     |
|                                                                       |
| \]                                                                    |
|                                                                       |
| }                                                                     |
+-----------------------------------------------------------------------+

**3.2.3 --- Timeout & Repeat Logic**

If the user does not respond within timeout_sec, the system should
repeat the challenge with a slightly different phrasing to indicate
it\'s waiting. After a second timeout, it pauses and asks the user to
confirm they want to continue or abort.

+-----------------------------------------------------------------------+
| // In ChecklistManager::Tick() (called periodically):                 |
|                                                                       |
| if (m_state == ChecklistState::ListeningForAnswer) {                  |
|                                                                       |
| auto elapsed = Clock::now() - m_challengeTime;                        |
|                                                                       |
| if (elapsed \> m_currentItem.timeout_sec \* 1s) {                     |
|                                                                       |
| m_repeatCount++;                                                      |
|                                                                       |
| if (m_repeatCount == 1)                                               |
|                                                                       |
| m_voice-\>Speak(\'Say again, \' + m_currentItem.challenge);           |
|                                                                       |
| else if (m_repeatCount \>= 2) {                                       |
|                                                                       |
| m_voice-\>Speak(\'Checklist paused. Continue or abort?\');            |
|                                                                       |
| m_state = ChecklistState::ChallengePlayed; // wait for continue/abort |
|                                                                       |
| }                                                                     |
|                                                                       |
| m_challengeTime = Clock::now();                                       |
|                                                                       |
| }                                                                     |
|                                                                       |
| }                                                                     |
+-----------------------------------------------------------------------+

**3.3 --- Phase 3 Task Table**

  ----------------------------------------------------------------------------------
  **\#**   **Task**                         **Owner**     **Est.      **Priority**
                                                          Time**      
  -------- -------------------------------- ------------- ----------- --------------
  1        Define Sequence JSON schema and  Dev           30 min      Critical
           create data/sequences/ directory                           

  2        Implement SequenceRunner class   Dev           2 hrs       Critical
           with async thread execution                                

  3        Implement Stop()/abort mechanism Dev           45 min      High
           (voice trigger: \'abort                                    
           sequence\')                                                

  4        Write complete                   Dev           1.5 hrs     Critical
           cold_start_f4e.json sequence                               
           (all steps)                                                

  5        Write engine_shutdown_f4e.json   Dev           45 min      High
           sequence                                                   

  6        Define ChecklistItem struct and  Dev           30 min      Critical
           ChecklistState enum                                        

  7        Implement ChecklistManager state Dev           3 hrs       Critical
           machine with TTS/ASR handoff                               

  8        Implement timeout + repeat logic Dev           1 hr        High
           with progressive prompting                                 

  9        Write landing_checklist_f4e.json Dev           1 hr        Critical
           with all items                                             

  10       Write takeoff_checklist_f4e.json Dev           45 min      High

  11       Register sequence/checklist      Dev           30 min      High
           trigger phrases in                                         
           PatternMatcher                                             

  12       Test full cold start: voice      Dev           1 hr        Critical
           trigger -\> all BIOS commands                              
           execute -\> voice commentary                               
           plays                                                      

  13       Test landing checklist: complete Dev           1 hr        Critical
           all items, test timeout, test                              
           abort                                                      
  ----------------------------------------------------------------------------------

  -----------------------------------------------------------------------
  **✅ Phase 3 Complete When:** Cold start sequence runs end-to-end from
  voice trigger. Landing checklist completes all items and handles both
  correct responses and timeouts correctly. Abort command stops both
  sequence and checklist mid-run.

  -----------------------------------------------------------------------

**Phase 4: UI Design with Nuklear**

Nuklear is an immediate-mode GUI library --- ideal for a tool like this
because it is lightweight, requires no external dependencies, and
integrates cleanly into a game-adjacent C++ application. The design
philosophy is \'set it and forget it\': the window should provide
at-a-glance status and config, then stay out of the way.

  -----------------------------------------------------------------------
  **🎯 Goal:** A floating, always-on-top overlay window with 4 tabs:
  Monitor (live status), Checklists (visual progress), Config (settings),
  Debug (raw BIOS stream). The window must never freeze the audio
  processing threads.

  -----------------------------------------------------------------------

**4.1 --- UI Architecture: Threading Rules**

The single most important rule for the Nuklear UI: it must run on the
main thread, and it must NEVER call directly into VoiceManager or
SequenceRunner in a blocking way. All cross-thread communication happens
through a thread-safe event queue.

+-----------------------------------------------------------------------+
| // Main loop structure:                                               |
|                                                                       |
| while (running) {                                                     |
|                                                                       |
| PollWindowEvents();                                                   |
|                                                                       |
| ProcessUiEventQueue(); // drain commands queued by VoiceManager       |
|                                                                       |
| nk_begin(ctx, \'Disco\', \...);                                       |
|                                                                       |
| RenderMonitorTab();                                                   |
|                                                                       |
| RenderChecklistTab();                                                 |
|                                                                       |
| RenderConfigTab();                                                    |
|                                                                       |
| RenderDebugTab();                                                     |
|                                                                       |
| nk_end(ctx);                                                          |
|                                                                       |
| RenderFrame();                                                        |
|                                                                       |
| }                                                                     |
+-----------------------------------------------------------------------+

**4.2 --- Tab 1: Monitor (Home Screen)**

This is the default view. It shows the pilot everything they need to
know at a glance without requiring any interaction.

**4.2.1 --- Layout Specification**

-   Header row: Large text showing detected aircraft module (e.g.,
    \'F-4E PHANTOM II\'). Color: green when connected to DCS, amber when
    searching, red when disconnected.

-   Status row: Three indicator dots with labels --- \'DCS Connection\',
    \'Mic Input\', \'TTS Engine\'. Each is a colored circle (green/red)
    rendered with nk_fill_circle().

-   Listening indicator: Animated microphone icon or pulsing circle. Use
    a sine wave on alpha to create a breathing effect when actively
    listening.

-   Transcript log: Scrollable text area showing last 20 lines of
    dialog. Format: \'\[You\] Gear down\' / \'\[Disco\] Gear is down,
    confirmed.\' Use nk_list_view for performance.

-   Active mode display: Small badge showing current mode (e.g., \'VOICE
    ACTIVE\', \'PTT MODE\', \'SEQUENCE RUNNING\').

**4.2.2 --- Nuklear Monitor Tab Code Sketch**

+-----------------------------------------------------------------------+
| void RenderMonitorTab(nk_context\* ctx) {                             |
|                                                                       |
| // Aircraft display                                                   |
|                                                                       |
| nk_layout_row_dynamic(ctx, 40, 1);                                    |
|                                                                       |
| nk_label(ctx, g_state.activeAircraft.c_str(), NK_TEXT_CENTERED);      |
|                                                                       |
| // Status indicators                                                  |
|                                                                       |
| nk_layout_row_static(ctx, 20, 20, 3);                                 |
|                                                                       |
| struct nk_color dcsColor = g_state.dcsConnected ? nk_rgb(0,200,0) :   |
| nk_rgb(200,0,0);                                                      |
|                                                                       |
| struct nk_color micColor = g_state.micActive ? nk_rgb(0,200,0) :      |
| nk_rgb(200,0,0);                                                      |
|                                                                       |
| struct nk_color ttsColor = g_state.ttsReady ? nk_rgb(0,200,0) :       |
| nk_rgb(200,0,0);                                                      |
|                                                                       |
| // Draw circles in canvas using nk_command_buffer                     |
|                                                                       |
| // Transcript scroll                                                  |
|                                                                       |
| nk_layout_row_dynamic(ctx, 300, 1);                                   |
|                                                                       |
| if (nk_group_begin(ctx, \'transcript\', NK_WINDOW_BORDER)) {          |
|                                                                       |
| for (auto& line : g_state.transcript) {                               |
|                                                                       |
| nk_layout_row_dynamic(ctx, 18, 1);                                    |
|                                                                       |
| nk_label(ctx, line.c_str(), NK_TEXT_LEFT);                            |
|                                                                       |
| }                                                                     |
|                                                                       |
| nk_group_end(ctx);                                                    |
|                                                                       |
| }                                                                     |
|                                                                       |
| }                                                                     |
+-----------------------------------------------------------------------+

**4.3 --- Tab 2: Checklists**

Visual representation of the active checklist. Items display as rows
with a checkbox that animates to checked when the item is confirmed by
voice. This gives the pilot a visual backup to the audio prompts.

+-----------------------------------------------------------------------+
| void RenderChecklistTab(nk_context\* ctx) {                           |
|                                                                       |
| if (!g_state.checklistActive) {                                       |
|                                                                       |
| nk_label(ctx, \'No checklist running.\', NK_TEXT_CENTERED);           |
|                                                                       |
| nk_label(ctx, \'Say: run landing checklist\', NK_TEXT_CENTERED);      |
|                                                                       |
| return;                                                               |
|                                                                       |
| }                                                                     |
|                                                                       |
| auto& cl = g_state.activeChecklist;                                   |
|                                                                       |
| nk_label(ctx, cl.name.c_str(), NK_TEXT_CENTERED);                     |
|                                                                       |
| for (int i = 0; i \< cl.items.size(); ++i) {                          |
|                                                                       |
| nk_layout_row_template_begin(ctx, 25);                                |
|                                                                       |
| nk_layout_row_template_push_static(ctx, 30); // checkbox              |
|                                                                       |
| nk_layout_row_template_push_dynamic(ctx); // label                    |
|                                                                       |
| nk_layout_row_template_end(ctx);                                      |
|                                                                       |
| bool done = (i \< cl.currentIndex);                                   |
|                                                                       |
| bool active = (i == cl.currentIndex);                                 |
|                                                                       |
| nk_checkbox_label(ctx, \'\', &done);                                  |
|                                                                       |
| // Highlight current item                                             |
|                                                                       |
| if (active) {                                                         |
|                                                                       |
| // Use nk_style_push_color to set text color to yellow                |
|                                                                       |
| }                                                                     |
|                                                                       |
| nk_label(ctx, cl.items\[i\].challenge.c_str(), NK_TEXT_LEFT);         |
|                                                                       |
| }                                                                     |
|                                                                       |
| }                                                                     |
+-----------------------------------------------------------------------+

**4.4 --- Tab 3: Config**

The Config tab persists settings to a disco.ini or disco_config.json
file on close. Settings must survive restarts without requiring the user
to re-configure.

-   Microphone selector: nk_combo() populated with device names from
    miniaudio\'s ma_context_enumerate_devices(). Selecting a new device
    calls VoiceManager::ChangeMicDevice() without restart.

-   Voice model selector: nk_combo() listing available .onnx files from
    the models/tts/ directory. Changing model reloads the TTS engine.

-   Input mode toggle: nk_option_label() for \'Always Listening\' vs
    \'Push to Talk\'. PTT key binding shows a nk_button that enters
    \'press a key\' capture mode.

-   Master volume sliders: nk_slider_float() for TTS volume and banter
    volume independently.

-   Banter toggle: nk_checkbox_label() to enable/disable
    context-triggered banter entirely.

-   Save button: Writes all config values to JSON file.

**4.5 --- Tab 4: Debug**

The debug tab is for development and troubleshooting. It should be the
last tab, visually unobtrusive, and hidden or minimized in release
builds unless a \--debug flag is passed.

-   Raw BIOS integer stream: Scrolling list of the last 50 DCS-BIOS
    messages received, shown as \'ID: VALUE\' pairs.

-   ASR confidence display: Show the Sherpa ASR confidence score for the
    last recognition alongside the recognized text. This helps diagnose
    why certain commands are not being recognized.

-   Intent resolution trace: Show \'Heard: gear down -\> Normalized:
    gear down -\> Matched: GEAR_DOWN_CMD -\> BIOS: GEAR_LEVER=0\'.

-   Manual command entry: A text input box allowing manual injection of
    commands for testing without voice.

-   Latency display: Rolling average of command-to-BIOS-ack latency in
    milliseconds.

**4.6 --- Phase 4 Task Table**

  ----------------------------------------------------------------------------------
  **\#**   **Task**                         **Owner**     **Est.      **Priority**
                                                          Time**      
  -------- -------------------------------- ------------- ----------- --------------
  1        Set up Nuklear with your chosen  Dev           2 hrs       Critical
           backend (SDL2 or Win32 GDI)                                

  2        Create main window with 4-tab    Dev           1 hr        Critical
           layout and always-on-top flag                              

  3        Implement Monitor tab: aircraft  Dev           2 hrs       Critical
           display, status dots, transcript                           
           scroll                                                     

  4        Add listening indicator          Dev           45 min      High
           animation (pulsing alpha on mic                            
           icon)                                                      

  5        Implement Checklist tab: item    Dev           1.5 hrs     High
           list with checkbox states +                                
           current item highlight                                     

  6        Implement Config tab: mic        Dev           2 hrs       High
           selector, voice selector, PTT                              
           toggle, volume sliders                                     

  7        Implement config persistence     Dev           1 hr        High
           (write/read disco_config.json on                           
           close/open)                                                

  8        Implement Debug tab: BIOS        Dev           2 hrs       Medium
           stream, ASR confidence, intent                             
           trace, manual entry                                        

  9        Create UIEventQueue for          Dev           1 hr        Critical
           thread-safe updates from                                   
           VoiceManager to UI                                         

  10       Wire VoiceManager transcript     Dev           45 min      High
           events -\> UIEventQueue -\>                                
           Monitor tab                                                

  11       Wire ChecklistManager state      Dev           45 min      High
           changes -\> Checklist tab                                  

  12       Test: UI stays responsive during Dev           30 min      Critical
           heavy ASR activity (no hitching)                           

  13       Test: Config changes persist     Dev           20 min      High
           across full application restart                            
  ----------------------------------------------------------------------------------

  -----------------------------------------------------------------------
  **✅ Phase 4 Complete When:** All 4 tabs render without visual
  artifacts. UI never freezes during active voice processing. Config
  settings survive restart. Checklist visual state matches the audio
  state.

  -----------------------------------------------------------------------

**Phase 5: Installer & Packaging with Inno Setup**

The installer is the user\'s first experience with the product. A poor
installer experience creates support tickets and negative first
impressions. The goal is a single .exe that a pilot with zero
programming experience can double-click and be flying within 5 minutes.

  -----------------------------------------------------------------------
  **🎯 Goal:** Installer detects DCS World, installs DCS-BIOS if missing,
  copies all files, creates Start Menu shortcut, and optionally downloads
  voice models during install. Tested on a fresh Windows VM with no
  developer tools.

  -----------------------------------------------------------------------

**5.1 --- What the Installer Must Do**

-   Bundle: Disco.exe, all required DLLs (sherpa-onnx, miniaudio,
    Nuklear dependencies), bundled data files (commands JSON, banter
    JSON, sequence files).

-   Detect: Read Windows Registry at HKCU\\Software\\Eagle Dynamics\\DCS
    World to find DCS installation path. Handle both stable and Open
    Beta.

-   Check DCS-BIOS: Look for %USERPROFILE%\\Saved
    Games\\DCS\\Scripts\\DCS-BIOS. If missing, offer to install
    automatically.

-   Install DCS-BIOS: Download latest release zip from GitHub, extract
    to Scripts folder, append dofile line to Export.lua (create
    Export.lua if it does not exist).

-   Install Disco: Copy files to %PROGRAMFILES%\\Disco or
    user-selectable path.

-   Download models (optional): Offer to download ONNX voice models
    during install (streaming \~200MB) rather than bundling in the
    installer.

-   Create shortcuts: Start Menu shortcut, optional Desktop shortcut.

-   Register uninstaller: Standard Add/Remove Programs entry.

**5.2 --- Inno Setup Script Structure**

The full script is in Appendix C. Here is the structural overview with
explanations for each section.

**5.2.1 --- \[Setup\] Section**

+-----------------------------------------------------------------------+
| \[Setup\]                                                             |
|                                                                       |
| AppName=Disco                                                         |
|                                                                       |
| AppVersion=1.0.0                                                      |
|                                                                       |
| AppPublisher=Your Name                                                |
|                                                                       |
| DefaultDirName={autopf}\\Disco                                        |
|                                                                       |
| DefaultGroupName=Disco                                                |
|                                                                       |
| OutputBaseFilename=Disco_Setup_v1.0.0                                 |
|                                                                       |
| Compression=lzma2/ultra64                                             |
|                                                                       |
| SolidCompression=yes                                                  |
|                                                                       |
| ArchitecturesInstallIn64BitMode=x64                                   |
|                                                                       |
| MinVersion=10.0 ; Windows 10 minimum                                  |
|                                                                       |
| PrivilegesRequired=lowest ; Do NOT require admin unless necessary     |
+-----------------------------------------------------------------------+

**5.2.2 --- \[Files\] Section**

+-----------------------------------------------------------------------+
| \[Files\]                                                             |
|                                                                       |
| ; Core executable and DLLs                                            |
|                                                                       |
| Source: \".\\build\\Release\\Disco.exe\"; DestDir: \"{app}\"          |
|                                                                       |
| Source: \".\\build\\Release\\sherpa-onnx.dll\"; DestDir: \"{app}\"    |
|                                                                       |
| Source: \".\\build\\Release\\onnxruntime.dll\"; DestDir: \"{app}\"    |
|                                                                       |
| ; Data files (no models - downloaded separately)                      |
|                                                                       |
| Source: \".\\data\\\*\"; DestDir: \"{app}\\data\"; Flags:             |
| recursesubdirs                                                        |
|                                                                       |
| ; Bundled DCS-BIOS zip (download during build or include here)\',     |
|                                                                       |
| Source: \".\\installer\\dcs-bios-latest.zip\"; DestDir: \"{tmp}\";    |
| Flags: deleteafterinstall                                             |
+-----------------------------------------------------------------------+

**5.2.3 --- \[Code\] Section: DCS-BIOS Detection & Install**

This Pascal Script runs during installation. It checks for DCS, verifies
DCS-BIOS, and patches Export.lua. This is the most complex part of the
installer.

+-----------------------------------------------------------------------+
| // (Pascal Script inside \[Code\] section)                            |
|                                                                       |
| function GetDCSPath: String;                                          |
|                                                                       |
| var                                                                   |
|                                                                       |
| RegPath: String;                                                      |
|                                                                       |
| begin                                                                 |
|                                                                       |
| Result := \'\';                                                       |
|                                                                       |
| // Try stable first, then Open Beta                                   |
|                                                                       |
| if RegQueryStringValue(HKCU,                                          |
|                                                                       |
| \'Software\\Eagle Dynamics\\DCS World\',                              |
|                                                                       |
| \'Path\', RegPath) then                                               |
|                                                                       |
| Result := RegPath                                                     |
|                                                                       |
| else if RegQueryStringValue(HKCU,                                     |
|                                                                       |
| \'Software\\Eagle Dynamics\\DCS World OpenBeta\',                     |
|                                                                       |
| \'Path\', RegPath) then                                               |
|                                                                       |
| Result := RegPath;                                                    |
|                                                                       |
| end;                                                                  |
|                                                                       |
| function GetSavedGamesPath: String;                                   |
|                                                                       |
| begin                                                                 |
|                                                                       |
| Result := ExpandConstant(\'{userdocs}\\..\\Saved Games\\DCS\');       |
|                                                                       |
| if not DirExists(Result) then                                         |
|                                                                       |
| Result := ExpandConstant(\'{userdocs}\\..\\Saved                      |
| Games\\DCS.openbeta\');                                               |
|                                                                       |
| end;                                                                  |
|                                                                       |
| procedure PatchExportLua(SavedGamesPath: String);                     |
|                                                                       |
| var                                                                   |
|                                                                       |
| ExportLua: String;                                                    |
|                                                                       |
| Content: String;                                                      |
|                                                                       |
| DosLine: String;                                                      |
|                                                                       |
| begin                                                                 |
|                                                                       |
| ExportLua := SavedGamesPath + \'\\Scripts\\Export.lua\';              |
|                                                                       |
| DosLine :=                                                            |
| \'d                                                                   |
| ofile(lfs.writedir()..\[\[\\Scripts\\DCS-BIOS\\BIOS.lua\]\])\'#13#10; |
|                                                                       |
| if FileExists(ExportLua) then begin                                   |
|                                                                       |
| LoadStringFromFile(ExportLua, Content);                               |
|                                                                       |
| if Pos(\'DCS-BIOS\', Content) = 0 then                                |
|                                                                       |
| SaveStringToFile(ExportLua, Content + #13#10 + DosLine, False);       |
|                                                                       |
| end else                                                              |
|                                                                       |
| SaveStringToFile(ExportLua, DosLine, False);                          |
|                                                                       |
| end;                                                                  |
+-----------------------------------------------------------------------+

**5.3 --- Model Download Strategy**

Sherpa-ONNX ASR and TTS models are 100--300MB each. Bundling them in the
installer produces a 400MB+ download, which is unacceptable for many
users. Instead, implement a first-run model downloader:

1.  Installer ships without models. Total installer size: \~15MB.

2.  On first launch, Disco detects models/ folder is empty and shows a
    model selection dialog.

3.  User picks voice (e.g., \'US English Male\', \'US English Female\').

4.  Disco downloads selected model from a hosted URL (GitHub Releases or
    your own CDN) with a progress bar.

5.  Models are cached locally. User never downloads again unless they
    change voice.

Alternatively, offer a \'full offline installer\' variant that bundles
one default model pair for users who want a single offline download.
Provide both on your releases page.

**5.4 --- Testing the Installer**

  -----------------------------------------------------------------------
  **⚠️ IMPORTANT:** Always test the installer on a fresh Windows VM with
  no development tools installed. Visual C++ redistributables, DirectX,
  .NET, and other common dev dependencies may not be present on end-user
  machines. Use Windows Sandbox or a clean VirtualBox snapshot.

  -----------------------------------------------------------------------

**5.4.1 --- Required DLL Bundle Checklist**

-   onnxruntime.dll (from ONNX Runtime release)

-   sherpa-onnx.dll (from sherpa-onnx release)

-   All sherpa-onnx dependent DLLs --- run \'dumpbin /dependents
    Disco.exe\' to find them

-   vcredist check: Either bundle VC++ 2022 Redist installer or compile
    with /MT (static CRT)

-   Run Disco.exe on clean VM before shipping --- this is mandatory

**5.5 --- Phase 5 Task Table**

  ----------------------------------------------------------------------------------
  **\#**   **Task**                         **Owner**     **Est.      **Priority**
                                                          Time**      
  -------- -------------------------------- ------------- ----------- --------------
  1        Install Inno Setup 6 and install Dev           20 min      Critical
           Inno Download Plugin (idp)                                 

  2        Write \[Setup\], \[Files\],      Dev           1.5 hrs     Critical
           \[Icons\], \[Run\] sections of                             
           setup.iss                                                  

  3        Write Pascal Script:             Dev           45 min      Critical
           GetDCSPath() registry detection                            

  4        Write Pascal Script:             Dev           45 min      Critical
           GetSavedGamesPath() + DCS-BIOS                             
           folder check                                               

  5        Write Pascal Script: DCS-BIOS    Dev           1.5 hrs     Critical
           zip extraction and file                                    
           placement                                                  

  6        Write Pascal Script:             Dev           1 hr        Critical
           PatchExportLua() with                                      
           existence + duplicate check                                

  7        Implement first-run model        Dev           3 hrs       High
           downloader dialog in Disco.exe                             

  8        Run dumpbin on Disco.exe to      Dev           30 min      Critical
           identify all DLL dependencies                              

  9        Compile Disco with static CRT    Dev           1 hr        Critical
           (/MT) or bundle VC++ Redist                                

  10       Do first full build of setup.exe Dev           30 min      High
           --- verify it produces under                               
           30MB                                                       

  11       Test install on clean Windows 10 Dev           2 hrs       Critical
           VM (no dev tools, no DCS-BIOS)                             

  12       Test install on system with      Dev           45 min      Critical
           DCS-BIOS already present (no                               
           duplicate patching)                                        

  13       Test uninstall --- verify        Dev           30 min      High
           DCS-BIOS is NOT removed (user                              
           may use it for other tools)                                

  14       Verify Export.lua is not         Dev           30 min      Critical
           corrupted by installer if it                               
           pre-existed                                                
  ----------------------------------------------------------------------------------

  -----------------------------------------------------------------------
  **✅ Phase 5 Complete When:** Setup.exe installs successfully on a
  clean Windows VM. DCS-BIOS is detected or installed automatically.
  Export.lua is patched without duplication. Disco launches and connects
  to DCS on first run. Uninstall removes Disco but leaves DCS-BIOS and
  Export.lua intact.

  -----------------------------------------------------------------------

**Master 5-Week Execution Timeline**

This timeline assumes a solo developer working approximately 2--3
focused hours per day. Adjust based on your availability. Phases with
(\*) can partially overlap if you are comfortable context-switching.

  --------------------------------------------------------------------------
  **Week**   **Phase**     **Key Deliverables**              **Acceptance
                                                             Test**
  ---------- ------------- --------------------------------- ---------------
  **Week 0   Phase 0       Rebrand everything to \'Disco\'.  grep finds zero
  (Day 1)**                Confirm clean build.              \'jester\' hits

  **Week 1** Phase 1       VoiceManager + ThreadSafeQueue.   Speak command
                           End-to-end audio loop wired to    -\> BIOS fires
                           ConversationManager.              -\> voice
                                                             confirms

  **Week 2** Phase 2       BIOS JSON parser. PatternMatcher  50 command
                           template expansion. Banter        phrasings
                           system.                           resolve
                                                             correctly

  **Week 3** Phase 3       SequenceRunner. ChecklistManager. Full cold start
                           Cold start + landing checklist    by voice only
                           JSON.                             

  **Week 4** Phase 4       Nuklear UI --- all 4 tabs.        UI stays
                           Thread-safe UI event queue.       responsive
                           Config persistence.               during active
                                                             ASR

  **Week 5** Phase 5       Inno Setup script. DCS-BIOS       Clean install
                           detection. Clean VM test.         works on fresh
                                                             Windows VM
  --------------------------------------------------------------------------

**Appendix C: Inno Setup --- Full Script Skeleton**

Save this as installer/setup.iss. Fill in your specific paths and DLL
names.

+-----------------------------------------------------------------------+
| \[Setup\]                                                             |
|                                                                       |
| AppName=Disco                                                         |
|                                                                       |
| AppVersion=1.0.0                                                      |
|                                                                       |
| DefaultDirName={autopf}\\Disco                                        |
|                                                                       |
| DefaultGroupName=Disco                                                |
|                                                                       |
| OutputBaseFilename=Disco_Setup_v1.0.0                                 |
|                                                                       |
| Compression=lzma2/ultra64                                             |
|                                                                       |
| SolidCompression=yes                                                  |
|                                                                       |
| MinVersion=10.0                                                       |
|                                                                       |
| PrivilegesRequired=lowest                                             |
|                                                                       |
| \[Files\]                                                             |
|                                                                       |
| Source: \"build\\Release\\Disco.exe\"; DestDir: \"{app}\"             |
|                                                                       |
| Source: \"build\\Release\\\*.dll\"; DestDir: \"{app}\"                |
|                                                                       |
| Source: \"data\\\*\"; DestDir: \"{app}\\data\"; Flags: recursesubdirs |
|                                                                       |
| Source: \"installer\\dcs-bios-latest.zip\"; DestDir: \"{tmp}\";       |
| Flags: deleteafterinstall                                             |
|                                                                       |
| \[Icons\]                                                             |
|                                                                       |
| Name: \"{group}\\Disco\"; Filename: \"{app}\\Disco.exe\"              |
|                                                                       |
| Name: \"{group}\\Uninstall Disco\"; Filename: \"{uninstallexe}\"      |
|                                                                       |
| \[Run\]                                                               |
|                                                                       |
| Filename: \"{app}\\Disco.exe\"; Description: \"Launch Disco\"; Flags: |
| postinstall nowait                                                    |
|                                                                       |
| \[Code\]                                                              |
|                                                                       |
| function GetDCSPath: String;                                          |
|                                                                       |
| var RegPath: String;                                                  |
|                                                                       |
| begin                                                                 |
|                                                                       |
| Result := \'\';                                                       |
|                                                                       |
| if RegQueryStringValue(HKCU, \'Software\\Eagle Dynamics\\DCS World\', |
| \'Path\', RegPath)                                                    |
|                                                                       |
| then Result := RegPath                                                |
|                                                                       |
| else if RegQueryStringValue(HKCU, \'Software\\Eagle Dynamics\\DCS     |
| World OpenBeta\', \'Path\', RegPath)                                  |
|                                                                       |
| then Result := RegPath;                                               |
|                                                                       |
| end;                                                                  |
|                                                                       |
| function GetSavedGamesPath: String;                                   |
|                                                                       |
| begin                                                                 |
|                                                                       |
| Result := ExpandConstant(\'{userdocs}\\..\\Saved Games\\DCS\');       |
|                                                                       |
| if not DirExists(Result) then                                         |
|                                                                       |
| Result := ExpandConstant(\'{userdocs}\\..\\Saved                      |
| Games\\DCS.openbeta\');                                               |
|                                                                       |
| end;                                                                  |
|                                                                       |
| procedure PatchExportLua(SGPath: String);                             |
|                                                                       |
| var ExportLua, Content, Line: String;                                 |
|                                                                       |
| begin                                                                 |
|                                                                       |
| ExportLua := SGPath + \'\\Scripts\\Export.lua\';                      |
|                                                                       |
| Line :=                                                               |
| \'d                                                                   |
| ofile(lfs.writedir()..\[\[\\Scripts\\DCS-BIOS\\BIOS.lua\]\])\'#13#10; |
|                                                                       |
| if FileExists(ExportLua) then begin                                   |
|                                                                       |
| LoadStringFromFile(ExportLua, Content);                               |
|                                                                       |
| if Pos(\'DCS-BIOS\', Content) = 0 then                                |
|                                                                       |
| SaveStringToFile(ExportLua, Content + #13#10 + Line, False);          |
|                                                                       |
| end else                                                              |
|                                                                       |
| SaveStringToFile(ExportLua, Line, False);                             |
|                                                                       |
| end;                                                                  |
|                                                                       |
| procedure CurStepChanged(CurStep: TSetupStep);                        |
|                                                                       |
| var SGPath: String;                                                   |
|                                                                       |
| begin                                                                 |
|                                                                       |
| if CurStep = ssPostInstall then begin                                 |
|                                                                       |
| SGPath := GetSavedGamesPath;                                          |
|                                                                       |
| if SGPath \<\> \'\' then begin                                        |
|                                                                       |
| // Extract DCS-BIOS if not present                                    |
|                                                                       |
| if not DirExists(SGPath + \'\\Scripts\\DCS-BIOS\') then begin         |
|                                                                       |
| CreateDir(SGPath + \'\\Scripts\');                                    |
|                                                                       |
| // UnzipFile from {tmp} to SGPath + \'\\Scripts\\\'                   |
|                                                                       |
| end;                                                                  |
|                                                                       |
| PatchExportLua(SGPath);                                               |
|                                                                       |
| end;                                                                  |
|                                                                       |
| end;                                                                  |
|                                                                       |
| end;                                                                  |
+-----------------------------------------------------------------------+

**Appendix D: Banter Style Guide**

These guidelines keep Disco feeling like a professional, competent
co-pilot without infringing on Heatblur\'s Jester character IP.

**The Archetype: Professional Under Pressure**

Disco is not comedic. He is a competent, slightly world-weary WSO who
has seen a lot and keeps it professional. He is allowed occasional dry
observations but is never jokey or sarcastic.

**Good Examples**

-   \'Solid copy.\' --- Confirmation

-   \'Good tone.\' --- Weapon system context

-   \'Watch the Gs.\' --- High G warning

-   \'Speed looks low.\' --- Airspeed advisory

-   \'Bingo fuel. Your call.\' --- Fuel state (places decision with
    pilot)

-   \'We have a light.\' --- Master caution (factual, not alarmed)

-   \'Standby\...\' --- Latency filler

-   \'Working on it.\' --- Latency filler

-   \'Copy, one sec.\' --- Latency filler

**What to Avoid**

-   Jokes or punchlines --- these age badly and break immersion

-   Specific Jester lore references (F-14 Tomcat specific language,
    Heatblur character quirks)

-   Overly casual language (\'Sure thing boss\', \'You got it dude\')

-   Excessive confirmations (do not say \'Roger that, copy, confirmed,
    understood\' --- pick one)

-   Apologies (\'Sorry about that!\', \'My bad!\') --- a WSO does not
    apologize, he corrects

**Latency Fillers --- The Most Important Category**

These short audio clips are played immediately when a command is
recognized but before the BIOS response confirms execution. They mask
the inherent latency of the pipeline and make the interaction feel
natural. Record these with a slight hesitation or intake of breath for
realism: \'Uhh\...\', \'Standby\...\', \'Working on it\...\', \'Copy,
one sec.\', \'Checking\...\'

**Appendix E: Testing & Validation Master Checklist**

Run this full checklist before each release candidate. Check off items
as they pass.

**Voice Pipeline**

-   ASR recognizes commands in a quiet room at normal conversational
    volume

-   ASR recognizes commands with DCS audio playing at typical game
    volume

-   System does NOT loop on its own TTS output (mute guard is working)

-   PTT mode functions correctly --- no listening when key is not held

-   Rapid successive commands do not crash or deadlock

-   Speaking during TTS playback (in Always-On mode) is gracefully
    ignored

**Command Resolution**

-   50-command test suite passes (all phrasings resolve to correct
    intent)

-   Unrecognized commands produce a clear \'say again\' response, not
    silence

-   DCS-BIOS values change in-sim when commands are executed

-   Module detection correctly identifies the loaded aircraft

**Sequences & Checklists**

-   Cold start sequence runs end-to-end without errors

-   Sequence can be aborted mid-run by voice

-   Landing checklist advances on correct responses

-   Landing checklist repeats on timeout

-   Landing checklist aborts on repeated timeout

**UI**

-   Monitor tab transcript updates in real time without lag

-   Status dots reflect actual connection state (disconnect DCS and
    verify red dot)

-   Checklist tab matches audio state exactly

-   Config changes persist after full application close and reopen

-   Debug tab shows correct ASR confidence scores

**Installer**

-   Clean install succeeds on Windows 10 VM (no dev tools)

-   Clean install succeeds on Windows 11 VM

-   DCS-BIOS installed correctly when not present

-   DCS-BIOS not re-installed or corrupted when already present

-   Export.lua patched correctly when file exists with other content

-   Export.lua created correctly when file does not exist

-   Export.lua NOT duplicated with two DCS-BIOS dofile lines

-   Uninstaller removes Disco.exe and data files

-   Uninstaller does NOT remove DCS-BIOS or modify Export.lua

-   Start Menu shortcut functions after install

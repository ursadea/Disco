**PROJECT DISCO**

DCS World AI Co-Pilot --- Full Implementation Plan

**PART 1 OF 2**

Phases 0--2: Rebranding, Voice Integration & Content Scaling

*Based on: final_mile_roadmap.md*

**Table of Contents**

Part 1 covers Phases 0 through 2 of the full 6-phase plan.

-   Phase 0: Rebranding (Critical / Immediate)

-   Phase 1: Voice Integration --- The Missing Link

-   Phase 2: Content Scaling --- Data Generation Engine

-   Appendix A: C++ Class Reference

-   Appendix B: File & Folder Structure

**Phase 0: Rebranding --- Critical / Immediate**

  -----------------------------------------------------------------------
  **⚠️ LEGAL RISK:** The name \"Jester AI\" is strongly associated with
  Heatblur Simulations\' F-14 RIO character in their DCS module. Shipping
  a third-party voice-control tool with the same name targeting the same
  aircraft creates a high risk of a Cease & Desist order. Rebrand before
  building any UI assets, icons, or installer packages.

  -----------------------------------------------------------------------

**0.1 --- Why This Is Phase 0**

Rebranding after shipping is exponentially more expensive than
rebranding now. Every icon, splash screen, installer registry key, DLL
description, About window, GitHub repo name, and user-facing string will
need to change. Doing it before UI work begins costs roughly 2 hours.
Doing it after costs days and risks breaking user installations.

**0.2 --- Chosen Name: Disco**

This plan uses \"Disco\" as the working title throughout. The name is
phonetically distinct, easy to say as a callsign, has no DCS trademark
conflict, and works well in voice context (e.g., \"Disco, gear down\").
You may choose a different name --- but replace it consistently.

**0.3 --- Full Rebranding Checklist**

  ----------------------------------------------------------------------------------
  **\#**   **Task**                         **Owner**     **Est.      **Priority**
                                                          Time**      
  -------- -------------------------------- ------------- ----------- --------------
  1        Rename top-level CMake project() Dev           5 min       Critical
           from \'JesterAI\' or similar to                            
           \'Disco\'                                                  

  2        Rename all C++ namespaces:       Dev           15 min      Critical
           namespace jester -\> namespace                             
           disco                                                      

  3        Update all #include guard        Dev           10 min      Critical
           macros: JESTER\_\* -\> DISCO\_\*                           

  4        Rename executable output target  Dev           5 min       Critical
           in CMakeLists.txt to Disco.exe                             

  5        Search entire codebase for       Dev           20 min      Critical
           case-insensitive \'jester\' and                            
           replace appropriately                                      

  6        Rename GitHub repository if      Dev           5 min       High
           public                                                     

  7        Update README.md title and all   Dev           15 min      High
           references                                                 

  8        Update any .rc (resource) file   Dev           10 min      High
           with product name, file                                    
           description, legal copyright                               

  9        Replace placeholder icon files   Dev           30 min      Medium
           (if any exist)                                             

  10       Update installer script name     Dev           10 min      High
           references (setup.iss etc.)                                
  ----------------------------------------------------------------------------------

**0.4 --- Safe Search/Replace Commands**

Run these from your project root in PowerShell or Git Bash. Always
commit first so you can revert.

+-----------------------------------------------------------------------+
| \# PowerShell --- search for all occurrences before replacing         |
|                                                                       |
| Get-ChildItem -Recurse -Include                                       |
| \*.cpp,\*.h,\*.cmake,\*.txt,\*.md,\*.json \|                          |
|                                                                       |
| Select-String -Pattern \"jester\" -CaseSensitive:\$false              |
|                                                                       |
| \# Git Bash --- find and replace in all source files                  |
|                                                                       |
| grep -rl \--include=\'\*.cpp\' \--include=\'\*.h\' \'jester\' . \| \\ |
|                                                                       |
| xargs sed -i \'s/jester/disco/g; s/Jester/Disco/g; s/JESTER/DISCO/g\' |
|                                                                       |
| \# Verify no stragglers remain                                        |
|                                                                       |
| grep -rl \'jester\\\|Jester\\\|JESTER\' . \--include=\'\*.cpp\'       |
| \--include=\'\*.h\'                                                   |
+-----------------------------------------------------------------------+

**0.5 --- Validation**

After renaming, confirm the project still compiles cleanly with a full
rebuild (not incremental). Fix any missed references that break the
build. This is your acceptance test for Phase 0.

  -----------------------------------------------------------------------
  **✅ Phase 0 Complete When:** cmake \--build . \--clean-first completes
  without errors. grep finds zero instances of \'jester\' in source
  files. The output binary is named Disco.exe.

  -----------------------------------------------------------------------

**Phase 1: Voice Integration --- The Missing Link**

This is the most architecturally significant phase. You currently have
two isolated subsystems: a working intent/command brain
(ConversationManager) and a working speech engine (Sherpa-ONNX). Phase 1
connects them with a proper audio pipeline.

  -----------------------------------------------------------------------
  **🎯 Goal:** Speak \"Gear Down\" → system transcribes it → routes to
  ConversationManager → looks up BIOS command → executes it → speaks
  confirmation back. End-to-end voice loop, no manual typing.

  -----------------------------------------------------------------------

**1.1 --- Architecture Overview**

The VoiceManager is the central nervous system. It owns the Sherpa-ONNX
instances and mediates between the audio hardware and the command logic.
Nothing in ConversationManager should know about audio --- it only
handles text in and text out.

+-----------------------------------------------------------------------+
| \[Microphone / miniaudio\]                                            |
|                                                                       |
| \|                                                                    |
|                                                                       |
| v                                                                     |
|                                                                       |
| \[VoiceManager\] ──owns──\> \[SherpaOnnxASR\]                         |
|                                                                       |
| \| \^ \[SherpaOnnxTTS\]                                               |
|                                                                       |
| \| \|                                                                 |
|                                                                       |
| VoiceCommandDetected event                                            |
|                                                                       |
| \| \|                                                                 |
|                                                                       |
| v \|                                                                  |
|                                                                       |
| \[ConversationManager\]                                               |
|                                                                       |
| \|                                                                    |
|                                                                       |
| v                                                                     |
|                                                                       |
| \[CommandExecutor\] \--\> DCS-BIOS UDP                                |
+-----------------------------------------------------------------------+

**1.2 --- VoiceManager Class: Full Specification**

**1.2.1 Header: VoiceManager.h**

+-----------------------------------------------------------------------+
| #pragma once                                                          |
|                                                                       |
| #include \<thread\>                                                   |
|                                                                       |
| #include \<atomic\>                                                   |
|                                                                       |
| #include \<string\>                                                   |
|                                                                       |
| #include \"ThreadSafeQueue.h\"                                        |
|                                                                       |
| #include \"SherpaOnnxWrapper.h\"                                      |
|                                                                       |
| namespace disco {                                                     |
|                                                                       |
| class ConversationManager; // forward declare                         |
|                                                                       |
| class VoiceManager {                                                  |
|                                                                       |
| public:                                                               |
|                                                                       |
| explicit VoiceManager(ConversationManager& cm);                       |
|                                                                       |
| \~VoiceManager();                                                     |
|                                                                       |
| bool Initialize(const std::string& asrModelPath,                      |
|                                                                       |
| const std::string& ttsModelPath,                                      |
|                                                                       |
| int micDeviceIndex = -1); // -1 = default                             |
|                                                                       |
| void Shutdown();                                                      |
|                                                                       |
| void Speak(const std::string& text); // called by ConversationManager |
|                                                                       |
| bool IsSpeaking() const { return m_isSpeaking.load(); }               |
|                                                                       |
| private:                                                              |
|                                                                       |
| void InputThread(); // mic -\> ASR -\> event                          |
|                                                                       |
| void ProcessingThread(); // queue consumer                            |
|                                                                       |
| ConversationManager& m_cm;                                            |
|                                                                       |
| SherpaOnnxWrapper m_asr;                                              |
|                                                                       |
| SherpaOnnxWrapper m_tts;                                              |
|                                                                       |
| ThreadSafeQueue\<float\> m_audioQueue;                                |
|                                                                       |
| std::thread m_inputThread;                                            |
|                                                                       |
| std::thread m_processingThread;                                       |
|                                                                       |
| std::atomic\<bool\> m_running{false};                                 |
|                                                                       |
| std::atomic\<bool\> m_isSpeaking{false};                              |
|                                                                       |
| };                                                                    |
|                                                                       |
| } // namespace disco                                                  |
+-----------------------------------------------------------------------+

**1.2.2 Implementation: VoiceManager.cpp --- InputThread**

The input thread runs continuously, sampling from the microphone via
miniaudio\'s callback, then pushing float samples into the thread-safe
queue. The critical guard here is the mute-while-speaking check ---
without this, the system will hear its own TTS output and loop.

+-----------------------------------------------------------------------+
| void VoiceManager::InputThread() {                                    |
|                                                                       |
| ma_device device;                                                     |
|                                                                       |
| ma_device_config config =                                             |
| ma_device_config_init(ma_device_type_capture);                        |
|                                                                       |
| config.capture.format = ma_format_f32;                                |
|                                                                       |
| config.capture.channels = 1;                                          |
|                                                                       |
| config.sampleRate = 16000; // Sherpa expects 16kHz                    |
|                                                                       |
| config.dataCallback = \[\](ma_device\* dev, void\*, const void\* in,  |
| uint32_t n) {                                                         |
|                                                                       |
| auto\* self = static_cast\<VoiceManager\*\>(dev-\>pUserData);         |
|                                                                       |
| // KEY: Do NOT push audio while TTS is playing                        |
|                                                                       |
| if (self-\>m_isSpeaking.load()) return;                               |
|                                                                       |
| const float\* samples = static_cast\<const float\*\>(in);             |
|                                                                       |
| for (uint32_t i = 0; i \< n; ++i)                                     |
|                                                                       |
| self-\>m_audioQueue.Push(samples\[i\]);                               |
|                                                                       |
| };                                                                    |
|                                                                       |
| config.pUserData = this;                                              |
|                                                                       |
| ma_device_init(nullptr, &config, &device);                            |
|                                                                       |
| ma_device_start(&device);                                             |
|                                                                       |
| while (m_running.load()) std::this_thread::sleep_for(50ms);           |
|                                                                       |
| ma_device_uninit(&device);                                            |
|                                                                       |
| }                                                                     |
+-----------------------------------------------------------------------+

**1.2.3 Implementation: VoiceManager.cpp --- ProcessingThread**

The processing thread drains the audio queue in chunks and feeds them to
the Sherpa ASR engine. When the engine signals end-of-utterance, the
recognized text is dispatched to ConversationManager.

+-----------------------------------------------------------------------+
| void VoiceManager::ProcessingThread() {                               |
|                                                                       |
| constexpr int CHUNK = 1600; // 100ms at 16kHz                         |
|                                                                       |
| std::vector\<float\> chunk;                                           |
|                                                                       |
| chunk.reserve(CHUNK);                                                 |
|                                                                       |
| while (m_running.load()) {                                            |
|                                                                       |
| chunk.clear();                                                        |
|                                                                       |
| for (int i = 0; i \< CHUNK; ++i) {                                    |
|                                                                       |
| float sample = 0.0f;                                                  |
|                                                                       |
| if (m_audioQueue.TryPop(sample))                                      |
|                                                                       |
| chunk.push_back(sample);                                              |
|                                                                       |
| }                                                                     |
|                                                                       |
| if (chunk.empty()) {                                                  |
|                                                                       |
| std::this_thread::sleep_for(10ms);                                    |
|                                                                       |
| continue;                                                             |
|                                                                       |
| }                                                                     |
|                                                                       |
| m_asr.AcceptWaveform(chunk.data(), chunk.size());                     |
|                                                                       |
| if (m_asr.IsEndpoint()) {                                             |
|                                                                       |
| std::string text = m_asr.GetResult();                                 |
|                                                                       |
| m_asr.Reset();                                                        |
|                                                                       |
| if (!text.empty()) {                                                  |
|                                                                       |
| // Dispatch on a separate thread to not block audio                   |
|                                                                       |
| std::thread(\[this, text\](){                                         |
|                                                                       |
| std::string response = m_cm.ProcessInput(text);                       |
|                                                                       |
| if (!response.empty()) Speak(response);                               |
|                                                                       |
| }).detach();                                                          |
|                                                                       |
| }                                                                     |
|                                                                       |
| }                                                                     |
|                                                                       |
| }                                                                     |
|                                                                       |
| }                                                                     |
+-----------------------------------------------------------------------+

**1.2.4 Implementation: VoiceManager::Speak()**

+-----------------------------------------------------------------------+
| void VoiceManager::Speak(const std::string& text) {                   |
|                                                                       |
| m_isSpeaking.store(true);                                             |
|                                                                       |
| // TTS is synchronous --- generates audio then plays it               |
|                                                                       |
| auto audioData = m_tts.Generate(text);                                |
|                                                                       |
| PlayAudioBlocking(audioData); // your miniaudio playback helper       |
|                                                                       |
| m_isSpeaking.store(false);                                            |
|                                                                       |
| }                                                                     |
+-----------------------------------------------------------------------+

**1.3 --- ThreadSafeQueue Implementation**

This is a standard lock-based queue. For this use case (audio at 16kHz)
a mutex-based implementation is sufficient. Lock-free variants add
complexity that is not warranted here.

+-----------------------------------------------------------------------+
| template\<typename T\>                                                |
|                                                                       |
| class ThreadSafeQueue {                                               |
|                                                                       |
| std::queue\<T\> m_queue;                                              |
|                                                                       |
| mutable std::mutex m_mutex;                                           |
|                                                                       |
| public:                                                               |
|                                                                       |
| void Push(T val) {                                                    |
|                                                                       |
| std::lock_guard\<std::mutex\> lock(m_mutex);                          |
|                                                                       |
| m_queue.push(std::move(val));                                         |
|                                                                       |
| }                                                                     |
|                                                                       |
| bool TryPop(T& out) {                                                 |
|                                                                       |
| std::lock_guard\<std::mutex\> lock(m_mutex);                          |
|                                                                       |
| if (m_queue.empty()) return false;                                    |
|                                                                       |
| out = std::move(m_queue.front());                                     |
|                                                                       |
| m_queue.pop();                                                        |
|                                                                       |
| return true;                                                          |
|                                                                       |
| }                                                                     |
|                                                                       |
| size_t Size() const {                                                 |
|                                                                       |
| std::lock_guard\<std::mutex\> lock(m_mutex);                          |
|                                                                       |
| return m_queue.size();                                                |
|                                                                       |
| }                                                                     |
|                                                                       |
| };                                                                    |
+-----------------------------------------------------------------------+

**1.4 --- Event System Integration**

If your project already has an event bus (common in game-adjacent C++
projects), wire the VoiceCommandDetected event through it so UI
components can also subscribe (e.g., to display the transcript). If not,
the direct callback shown above is sufficient for Phase 1.

  --------------------------------------------------------------------------------------------------
  **\#**   **Task**                                         **Owner**     **Est.      **Priority**
                                                                          Time**      
  -------- ------------------------------------------------ ------------- ----------- --------------
  1        Create VoiceManager.h and VoiceManager.cpp files Dev           30 min      Critical
           in src/audio/                                                              

  2        Implement ThreadSafeQueue\<T\> template header   Dev           20 min      Critical

  3        Implement InputThread() with miniaudio capture + Dev           1 hr        Critical
           mute-while-speaking guard                                                  

  4        Implement ProcessingThread() with Sherpa ASR     Dev           1 hr        Critical
           chunk feeding and endpoint detection                                       

  5        Implement VoiceManager::Speak() --- TTS          Dev           45 min      Critical
           generation + blocking audio playback                                       

  6        Wire VoiceManager into main.cpp: Initialize() at Dev           20 min      Critical
           startup, Shutdown() on exit                                                

  7        Ensure                                           Dev           30 min      Critical
           ConversationManager::ProcessInput(std::string)                             
           returns std::string response                                               

  8        Test: speak \'test\' -\> verify text appears in  Dev           20 min      High
           console log before wiring full pipeline                                    

  9        Test end-to-end: speak a command -\> BIOS output Dev           1 hr        Critical
           -\> spoken confirmation                                                    

  10       Stress test: speak rapidly, verify no audio loop Dev           30 min      High
           or crash                                                                   
  --------------------------------------------------------------------------------------------------

**1.5 --- Latency & The Barge-In Problem**

When TTS is playing, the microphone will pick up the speaker output.
This creates a feedback loop where the system hears itself and tries to
process its own speech as a command. There are three mitigation
strategies, ordered by complexity:

-   Strategy A (Implemented above): Hard mute during TTS. The
    m_isSpeaking atomic flag blocks all audio input while Speak() is
    active. Simple and reliable. Downside: user cannot interrupt the AI
    mid-sentence.

-   Strategy B: Push-to-Talk (PTT) mode. Only listen while a key is
    held. Eliminates the echo problem entirely at the cost of
    convenience. Implement as an option in Config tab.

-   Strategy C: Software Acoustic Echo Cancellation (AEC). Use WebRTC\'s
    AEC module (open source). Allows true barge-in --- user can cut off
    the AI mid-sentence. Most complex, most natural-feeling. Implement
    this in a post-1.0 polish pass.

  -----------------------------------------------------------------------
  **✅ Phase 1 Complete When:** Speaking a DCS command results in the
  correct BIOS value being sent AND a voice confirmation being played
  back. ASR operates in a background thread with no UI lag. The system
  does not loop on its own TTS output.

  -----------------------------------------------------------------------

**Phase 2: Content Scaling --- Data Generation Engine**

The bottleneck for a multi-aircraft voice assistant is not code --- it
is content. A single aircraft like the F-4E Phantom has hundreds of
controls. Manually writing command definitions for each would take weeks
and produce an inconsistent, brittle result. Phase 2 builds automated
pipelines to generate this content at scale.

**2.1 --- Acquiring DCS-BIOS Control IDs**

Never guess control IDs. DCS-BIOS provides them authoritatively via its
built-in web interface. This is the ground truth source for all cockpit
control identifiers.

**2.1.1 --- Extracting the Control Reference**

1.  Start DCS World with DCS-BIOS installed and active.

2.  Open a browser and navigate to: http://localhost:2112/

3.  Click \'Control Reference\' in the DCS-BIOS web UI.

4.  Select your target aircraft module (e.g., F-4E).

5.  Use the browser\'s developer tools (F12 -\> Network tab) to find the
    JSON request, or locate ControlReference.json in your DCS-BIOS
    installation folder.

6.  Save the JSON file for processing.

**2.1.2 --- Python Parser: bios_to_commands.py**

This script reads the DCS-BIOS JSON export and produces a
CommandDefinitions.json suitable for your PatternMatcher. Run it once
per aircraft module update.

+-----------------------------------------------------------------------+
| #!/usr/bin/env python3                                                |
|                                                                       |
| \"\"\"                                                                |
|                                                                       |
| bios_to_commands.py --- Convert DCS-BIOS ControlReference.json        |
|                                                                       |
| to Disco CommandDefinitions.json format.                              |
|                                                                       |
| Usage: python bios_to_commands.py F4E.json F4E_commands.json          |
|                                                                       |
| \"\"\"                                                                |
|                                                                       |
| import json, sys, re                                                  |
|                                                                       |
| def snake_to_words(s):                                                |
|                                                                       |
| \"\"\"MASTER_ARM_SWITCH -\> Master Arm Switch\"\"\"                   |
|                                                                       |
| return \' \'.join(w.capitalize() for w in s.split(\'\_\'))            |
|                                                                       |
| def process_module(bios_data: dict) -\> list:                         |
|                                                                       |
| commands = \[\]                                                       |
|                                                                       |
| for category, controls in bios_data.items():                          |
|                                                                       |
| for ctrl_id, ctrl in controls.items():                                |
|                                                                       |
| if ctrl.get(\'momentary\') or ctrl.get(\'type\') in                   |
| (\'integer\',\'action\'):                                             |
|                                                                       |
| commands.append({                                                     |
|                                                                       |
| \"id\": ctrl_id,                                                      |
|                                                                       |
| \"display_name\": snake_to_words(ctrl_id),                            |
|                                                                       |
| \"category\": category,                                               |
|                                                                       |
| \"description\": ctrl.get(\"description\", \"\"),                     |
|                                                                       |
| \"type\": ctrl.get(\"type\", \"action\"),                             |
|                                                                       |
| \"value_range\": \[                                                   |
|                                                                       |
| ctrl.get(\'min_value\', 0),                                           |
|                                                                       |
| ctrl.get(\'max_value\', 1)                                            |
|                                                                       |
| \]                                                                    |
|                                                                       |
| })                                                                    |
|                                                                       |
| return commands                                                       |
|                                                                       |
| if \_\_name\_\_ == \'\_\_main\_\_\':                                  |
|                                                                       |
| with open(sys.argv\[1\]) as f: bios = json.load(f)                    |
|                                                                       |
| commands = process_module(bios)                                       |
|                                                                       |
| with open(sys.argv\[2\], \'w\') as f:                                 |
|                                                                       |
| json.dump(commands, f, indent=2)                                      |
|                                                                       |
| print(f\"Generated {len(commands)} commands -\> {sys.argv\[2\]}\")    |
+-----------------------------------------------------------------------+

**2.2 --- The Synonym / Variation Engine**

A user might say \"Set Master Arm On\", \"Master Arm Hot\", \"Arm the
master switch\", \"Toggle master arm\" --- all meaning the same thing.
Hardcoding every variation is impossible. Instead, build a combinatorial
expander that generates all valid phrasings at startup.

**2.2.1 --- Template JSON Format**

+-----------------------------------------------------------------------+
| {                                                                     |
|                                                                       |
| \"intent\": \"MASTER_ARM_ON\",                                        |
|                                                                       |
| \"bios_id\": \"MASTER_ARM_SWITCH\",                                   |
|                                                                       |
| \"bios_value\": 1,                                                    |
|                                                                       |
| \"templates\": \[                                                     |
|                                                                       |
| \"{verb} {noun} {state_on}\",                                         |
|                                                                       |
| \"{noun} {state_on}\",                                                |
|                                                                       |
| \"{verb} {noun}\"                                                     |
|                                                                       |
| \],                                                                   |
|                                                                       |
| \"verb\": \[\"Set\", \"Turn\", \"Switch\", \"Toggle\", \"Arm\"\],     |
|                                                                       |
| \"noun\": \[\"Master Arm\", \"Master Switch\", \"Arm Switch\",        |
| \"Master\"\],                                                         |
|                                                                       |
| \"state_on\": \[\"On\", \"Hot\", \"Armed\", \"Live\"\]                |
|                                                                       |
| }                                                                     |
+-----------------------------------------------------------------------+

**2.2.2 --- C++ PatternMatcher Expansion**

+-----------------------------------------------------------------------+
| // At startup, call this to expand all templates into a flat lookup   |
| map                                                                   |
|                                                                       |
| void PatternMatcher::ExpandTemplates(const json& templateDefs) {      |
|                                                                       |
| for (auto& def : templateDefs) {                                      |
|                                                                       |
| std::string intentId = def\[\'intent\'\];                             |
|                                                                       |
| for (auto& tmpl : def\[\'templates\'\]) {                             |
|                                                                       |
| auto phrases = GeneratePermutations(tmpl, def);                       |
|                                                                       |
| for (auto& phrase : phrases) {                                        |
|                                                                       |
| // Normalize: lowercase, strip punctuation                            |
|                                                                       |
| std::string norm = Normalize(phrase);                                 |
|                                                                       |
| m_lookupMap\[norm\] = intentId;                                       |
|                                                                       |
| }                                                                     |
|                                                                       |
| }                                                                     |
|                                                                       |
| }                                                                     |
|                                                                       |
| }                                                                     |
|                                                                       |
| std::vector\<std::string\> PatternMatcher::GeneratePermutations(      |
|                                                                       |
| const std::string& tmpl, const json& def) {                           |
|                                                                       |
| // Extract placeholder names from template like \"{verb}\"            |
|                                                                       |
| // For each placeholder, get the list of variants from def            |
|                                                                       |
| // Cartesian-product all variants -\> list of filled strings          |
|                                                                       |
| // \... (standard backtracking or itertools-style loop)               |
|                                                                       |
| }                                                                     |
+-----------------------------------------------------------------------+

**2.3 --- Banter & Personality System**

The banter system makes the AI feel alive. It requires two components: a
context monitor that watches DCS-BIOS telemetry values, and a response
library that provides varied, randomized reactions to different trigger
conditions.

**2.3.1 --- Context Monitor: Watching DCS-BIOS Values**

+-----------------------------------------------------------------------+
| // BanterTrigger.h                                                    |
|                                                                       |
| struct BanterTrigger {                                                |
|                                                                       |
| std::string biosId; // e.g. \'INDICATED_ALTITUDE\'                    |
|                                                                       |
| float threshold;                                                      |
|                                                                       |
| TriggerType type; // ABOVE, BELOW, SUSTAINED                          |
|                                                                       |
| float durationSec; // for SUSTAINED type                              |
|                                                                       |
| std::string intentKey; // maps to ResponseLibrary                     |
|                                                                       |
| };                                                                    |
|                                                                       |
| // Example triggers:                                                  |
|                                                                       |
| // { \'G_METER\', 6.0f, SUSTAINED, 3.0f, \'HIGH_G\' }                 |
|                                                                       |
| // { \'FUEL_INT\', 2000.0f, BELOW, 0.0f, \'BINGO_FUEL\' }             |
|                                                                       |
| // { \'MASTER_CAUTION\', 1.0f, ABOVE, 0.0f, \'MASTER_CAUTION\' }      |
+-----------------------------------------------------------------------+

**2.3.2 --- ResponseLibrary Class**

+-----------------------------------------------------------------------+
| class ResponseLibrary {                                               |
|                                                                       |
| // Map from intentKey -\> vector of response strings                  |
|                                                                       |
| std::unordered_map\<std::string,                                      |
|                                                                       |
| std::vector\<std::string\>\> m_responses;                             |
|                                                                       |
| std::mt19937 m_rng{std::random_device{}()};                           |
|                                                                       |
| public:                                                               |
|                                                                       |
| void LoadFromJson(const std::string& path);                           |
|                                                                       |
| std::string GetResponse(const std::string& key) {                     |
|                                                                       |
| auto& vec = m_responses.at(key);                                      |
|                                                                       |
| std::uniform_int_distribution\<\> dist(0, vec.size()-1);              |
|                                                                       |
| return vec\[dist(m_rng)\];                                            |
|                                                                       |
| }                                                                     |
|                                                                       |
| };                                                                    |
+-----------------------------------------------------------------------+

**2.3.3 --- Banter Response JSON**

+-----------------------------------------------------------------------+
| {                                                                     |
|                                                                       |
| \"HIGH_G\": \[                                                        |
|                                                                       |
| \"Watch the Gs!\",                                                    |
|                                                                       |
| \"Solid copy, hanging on.\",                                          |
|                                                                       |
| \"That\'s\... a lot of Gs.\",                                         |
|                                                                       |
| \"Ugh, warn me next time.\"                                           |
|                                                                       |
| \],                                                                   |
|                                                                       |
| \"BINGO_FUEL\": \[                                                    |
|                                                                       |
| \"Bingo fuel. Let\'s head home.\",                                    |
|                                                                       |
| \"We\'re at bingo, RTB recommended.\",                                |
|                                                                       |
| \"Fuel\'s low. Your call, but\...\"                                   |
|                                                                       |
| \],                                                                   |
|                                                                       |
| \"MASTER_CAUTION\": \[                                                |
|                                                                       |
| \"Master caution. Checking.\",                                        |
|                                                                       |
| \"We\'ve got a light.\",                                              |
|                                                                       |
| \"Something wants your attention.\"                                   |
|                                                                       |
| \],                                                                   |
|                                                                       |
| \"LATENCY_FILLER\": \[                                                |
|                                                                       |
| \"Standby\...\",                                                      |
|                                                                       |
| \"Working on it.\",                                                   |
|                                                                       |
| \"Copy, one sec.\",                                                   |
|                                                                       |
| \"Uhh\...\"                                                           |
|                                                                       |
| \]                                                                    |
|                                                                       |
| }                                                                     |
+-----------------------------------------------------------------------+

The LATENCY_FILLER category is especially important. When the system
receives a command but takes more than \~200ms to process it (common
during DCS-BIOS network round-trips), playing a filler audio clip masks
the delay and makes the interaction feel natural rather than broken.

**2.4 --- Phase 2 Task Table**

  -------------------------------------------------------------------------------------
  **\#**   **Task**                            **Owner**     **Est.      **Priority**
                                                             Time**      
  -------- ----------------------------------- ------------- ----------- --------------
  1        Download and save DCS-BIOS          Dev           15 min      Critical
           ControlReference.json for F-4E                                
           Phantom                                                       

  2        Write and test bios_to_commands.py  Dev           1 hr        Critical
           parser script                                                 

  3        Run parser on F-4E JSON, verify     Dev           30 min      Critical
           output CommandDefinitions JSON                                

  4        Design intent template JSON schema  Dev           45 min      High
           (verb/noun/state fields)                                      

  5        Write \~20 template definitions for Dev           2 hrs       High
           the most common F-4E controls                                 

  6        Implement                           Dev           2 hrs       High
           PatternMatcher::ExpandTemplates()                             
           and GeneratePermutations()                                    

  7        Add Normalize() function            Dev           30 min      High
           (lowercase, strip                                             
           punctuation/filler words)                                     

  8        Write 50-command test suite: verify Dev           1 hr        High
           synonyms all resolve to correct                               
           intent                                                        

  9        Create BanterTrigger system and     Dev           2 hrs       Medium
           DCS-BIOS monitor integration                                  

  10       Create ResponseLibrary class with   Dev           1 hr        Medium
           JSON loading                                                  

  11       Write banter JSON with at least 5   Dev           1 hr        Medium
           responses per trigger category                                

  12       Implement latency filler: play      Dev           45 min      Medium
           random filler clip while command                              
           processes                                                     

  13       Run parser on AH-64D and A-10C BIOS Dev           30 min      Low
           JSONs (future aircraft)                                       
  -------------------------------------------------------------------------------------

  -----------------------------------------------------------------------
  **✅ Phase 2 Complete When:** Saying 50 different phrasings of common
  commands all produce the correct BIOS output. G-force banter triggers
  correctly during a test flight. The latency filler plays during
  processing delays.

  -----------------------------------------------------------------------

**Appendix A: C++ Class Reference Summary**

Quick reference for all new classes introduced in Phases 0-2.

  ------------------------------------------------------------------------------
  **Class**              **File**        **Responsibility**
  ---------------------- --------------- ---------------------------------------
  VoiceManager           src/audio/      Owns ASR/TTS, runs input/processing
                                         threads, calls ConversationManager

  ThreadSafeQueue\<T\>   src/util/       Lock-based producer-consumer queue for
                                         float audio samples

  SherpaOnnxWrapper      src/audio/      Thin C++ wrapper around sherpa-onnx C
                                         API for ASR and TTS

  PatternMatcher         src/nlu/        Expands templates + normalizes +
                                         resolves spoken text to intent IDs

  BanterTrigger          src/context/    Struct defining DCS-BIOS threshold
                                         triggers for banter events

  ResponseLibrary        src/context/    Loads JSON, returns randomized response
                                         strings by category key

  ConversationManager    src/core/       Stateful handler: takes text in,
                                         returns response text out
  ------------------------------------------------------------------------------

**Appendix B: Recommended Folder Structure**

+-----------------------------------------------------------------------+
| Disco/                                                                |
|                                                                       |
| ├── CMakeLists.txt                                                    |
|                                                                       |
| ├── README.md                                                         |
|                                                                       |
| ├── src/                                                              |
|                                                                       |
| │ ├── main.cpp                                                        |
|                                                                       |
| │ ├── audio/                                                          |
|                                                                       |
| │ │ ├── VoiceManager.h / .cpp                                         |
|                                                                       |
| │ │ └── SherpaOnnxWrapper.h / .cpp                                    |
|                                                                       |
| │ ├── core/                                                           |
|                                                                       |
| │ │ ├── ConversationManager.h / .cpp                                  |
|                                                                       |
| │ │ └── CommandExecutor.h / .cpp                                      |
|                                                                       |
| │ ├── nlu/                                                            |
|                                                                       |
| │ │ ├── PatternMatcher.h / .cpp                                       |
|                                                                       |
| │ │ └── IntentResolver.h / .cpp                                       |
|                                                                       |
| │ ├── context/                                                        |
|                                                                       |
| │ │ ├── BanterTrigger.h                                               |
|                                                                       |
| │ │ └── ResponseLibrary.h / .cpp                                      |
|                                                                       |
| │ └── util/                                                           |
|                                                                       |
| │ └── ThreadSafeQueue.h                                               |
|                                                                       |
| ├── data/                                                             |
|                                                                       |
| │ ├── commands/                                                       |
|                                                                       |
| │ │ ├── F4E_commands.json                                             |
|                                                                       |
| │ │ └── A10C_commands.json                                            |
|                                                                       |
| │ ├── banter/                                                         |
|                                                                       |
| │ │ └── responses.json                                                |
|                                                                       |
| │ └── sequences/                                                      |
|                                                                       |
| │ └── cold_start_f4e.json                                             |
|                                                                       |
| ├── models/                                                           |
|                                                                       |
| │ ├── asr/ (sherpa-onnx ASR model files)                              |
|                                                                       |
| │ └── tts/ (sherpa-onnx TTS model files)                              |
|                                                                       |
| ├── tools/                                                            |
|                                                                       |
| │ └── bios_to_commands.py                                             |
|                                                                       |
| └── installer/                                                        |
|                                                                       |
| └── setup.iss                                                         |
+-----------------------------------------------------------------------+

Continue to Part 2 for Phase 3 (Sequences & Checklists), Phase 4
(Nuklear UI), and Phase 5 (Inno Setup Installer).

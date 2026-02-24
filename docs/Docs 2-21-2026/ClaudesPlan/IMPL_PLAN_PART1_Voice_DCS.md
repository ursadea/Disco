# Disco — Implementation Plan Part 1
## Lean Voice Engine Integration & DCS BIOS Interface

**Version:** 1.0  
**Date:** February 2026  
**Covers:** Next Steps 2 & 3 from 2-21_Status.md  
**Prerequisite:** The wxWidgets UI layer is complete and compiling cleanly. `UIEventQueue`, `DiscoUIState`, and all panel `Update*()` methods exist and function. `Application::Get()` is a working singleton.

---

## Step 2 — Voice Engine Integration

### 2.0 Overview

The Lean Voice Engine (LVE) is the single subsystem that replaces the separate Audio, ASR, and TTS stubs. It exposes one header and one API object. Your job in this step is to:

1. Embed or link LVE into the CMake build.
2. Wire its transcript callback into the application.
3. Drive the `MonitorPanel` transcript and mic indicator from it.
4. Surface the microphone device list in `ConfigPanel`.
5. Pass TTS audio through it whenever Disco speaks.

When this step is done, you will be able to speak into a microphone, see your words appear in the Monitor tab transcript, and hear a synthesized voice respond. No DCS connection is required yet.

---

### 2.1 Directory Layout

The Voice Engine lives as a peer subdirectory of `src/`. It must NOT be inside `src/` because it has its own `CMakeLists.txt` and model asset folders.

```
Disco/
├── lean_voice_engine/          ← Voice Engine root
│   ├── include/
│   │   └── lean_voice_engine/
│   │       ├── lean_voice_engine.h
│   │       ├── audio_manager.h
│   │       ├── whisper_asr_engine.h
│   │       ├── piper_tts_engine.h
│   │       ├── silero_vad.h
│   │       └── phonemizer.h
│   ├── src/
│   │   ├── lean_voice_engine.cpp
│   │   ├── audio_manager.cpp
│   │   ├── whisper_asr_engine.cpp
│   │   ├── piper_tts_engine.cpp
│   │   ├── silero_vad.cpp
│   │   └── phonemizer.cpp
│   ├── models/
│   │   ├── whisper-base.en.onnx
│   │   ├── piper-voice.onnx
│   │   ├── piper-voice.onnx.json
│   │   └── silero_vad.onnx
│   ├── third_party/
│   │   ├── miniaudio/          ← header-only
│   │   └── onnxruntime/        ← prebuilt binaries
│   └── CMakeLists.txt
├── src/
│   ├── core/
│   ├── ui/
│   └── ...
└── CMakeLists.txt              ← root
```

If LVE is already present from a previous attempt, verify the `models/` folder is populated. If any model file is zero bytes or absent, the ONNX sessions will silently return empty results.

---

### 2.2 CMake Integration

**Root `CMakeLists.txt` — additions:**

```cmake
# ── Lean Voice Engine ────────────────────────────────────────────────────────
add_subdirectory(lean_voice_engine)

target_link_libraries(Disco_app PRIVATE lean_voice_engine)

# Copy ONNX Runtime DLLs to the output directory (Windows only)
if(WIN32)
    add_custom_command(TARGET Disco_app POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/lean_voice_engine/third_party/onnxruntime/lib/onnxruntime.dll"
            $<TARGET_FILE_DIR:Disco_app>
        COMMENT "Copying onnxruntime.dll to output"
    )
endif()

# Copy model assets next to the executable
add_custom_command(TARGET Disco_app POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/lean_voice_engine/models"
        "$<TARGET_FILE_DIR:Disco_app>/models"
    COMMENT "Copying voice models to output"
)
```

> **Note:** If LVE's own `CMakeLists.txt` already handles the DLL copy, remove the duplicate above to avoid double-copy warnings.

Verify the build resolves by building the `lean_voice_engine` target in isolation first:

```powershell
cmake --build build --target lean_voice_engine --config Release
```

There should be zero linker errors before you touch `Application.cpp`.

---

### 2.3 LVE Public API Contract

Before writing any integration code, confirm the LVE header exposes at minimum these members. If it uses different names, substitute accordingly throughout this plan.

```cpp
// lean_voice_engine/include/lean_voice_engine/lean_voice_engine.h

namespace LVE {

struct TranscriptResult {
    std::string text;       // recognized speech, lower-case, trimmed
    float       confidence; // 0.0 – 1.0
};

class LeanVoiceEngine {
public:
    // Lifecycle
    bool Initialize(const std::string& modelsDir);
    void Shutdown();

    // ASR
    void SetTranscriptCallback(std::function<void(const TranscriptResult&)> cb);
    void StartListening();
    void StopListening();
    bool IsListening() const;

    // TTS
    void Speak(const std::string& text, bool interrupt = false);
    bool IsSpeaking() const;

    // Audio devices
    std::vector<std::string> EnumerateMicDevices();
    bool SetMicDevice(int deviceIndex);   // index into EnumerateMicDevices()

    // PTT support (optional; can be wired later)
    void SetPTTActive(bool active);
};

} // namespace LVE
```

If `EnumerateMicDevices` or `SetMicDevice` are absent, add them to `audio_manager.h/.cpp` now — they are required by `ConfigPanel`.

---

### 2.4 VoiceManager Wrapper

The existing `VoiceManager` stub becomes a thin wrapper that owns the `LeanVoiceEngine` instance and bridges its callbacks to the `UIEventQueue`. This keeps LVE out of `Application.cpp` directly and makes unit testing easier.

**File:** `src/core/VoiceManager.h`

```cpp
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "lean_voice_engine/lean_voice_engine.h"

// Forward declarations
class UIEventQueue;

class VoiceManager {
public:
    explicit VoiceManager(UIEventQueue& queue);
    ~VoiceManager();

    // Called by Application during startup
    bool Initialize(const std::string& modelsDir, int micDeviceIndex = -1);
    void Shutdown();

    // Called by ConfigPanel when user changes mic
    std::vector<std::string> GetMicDevices();
    void SetMicDevice(int index);

    // Called by ConversationManager (Step 5) to speak a response
    void Speak(const std::string& text, bool interrupt = false);
    bool IsSpeaking() const;

    // Called by ConfigPanel or PTT handler
    void StartListening();
    void StopListening();

    // Callback wired by ConversationManager so it gets raw transcripts
    void SetTranscriptCallback(std::function<void(const std::string& text, float confidence)> cb);

private:
    UIEventQueue&               uiQueue_;
    std::unique_ptr<LVE::LeanVoiceEngine> engine_;
    std::function<void(const std::string&, float)> transcriptCb_;
};
```

**File:** `src/core/VoiceManager.cpp`

```cpp
#include "VoiceManager.h"
#include "../ui/UIEventQueue.h"
#include "../ui/UIEvent.h"

VoiceManager::VoiceManager(UIEventQueue& queue)
    : uiQueue_(queue)
    , engine_(std::make_unique<LVE::LeanVoiceEngine>())
{}

VoiceManager::~VoiceManager() {
    Shutdown();
}

bool VoiceManager::Initialize(const std::string& modelsDir, int micDeviceIndex) {
    if (!engine_->Initialize(modelsDir)) {
        return false;
    }
    if (micDeviceIndex >= 0) {
        engine_->SetMicDevice(micDeviceIndex);
    }

    // Wire LVE transcript callback → UIEventQueue + optional app callback
    engine_->SetTranscriptCallback([this](const LVE::TranscriptResult& r) {
        // 1. Push to UI so the transcript panel updates
        UIEvent ev;
        ev.type    = UIEvent::Type::TranscriptLine;
        ev.payload = r.text;
        ev.side    = UIEvent::Side::User;
        uiQueue_.Push(ev);

        // 2. Push confidence update to debug panel
        UIEvent dbg;
        dbg.type       = UIEvent::Type::ASRConfidenceUpdate;
        dbg.confidence = r.confidence;
        uiQueue_.Push(dbg);

        // 3. Forward to ConversationManager if wired
        if (transcriptCb_) {
            transcriptCb_(r.text, r.confidence);
        }
    });

    return true;
}

void VoiceManager::Shutdown() {
    if (engine_) {
        engine_->StopListening();
        engine_->Shutdown();
    }
}

std::vector<std::string> VoiceManager::GetMicDevices() {
    return engine_->EnumerateMicDevices();
}

void VoiceManager::SetMicDevice(int index) {
    engine_->SetMicDevice(index);
}

void VoiceManager::Speak(const std::string& text, bool interrupt) {
    // Push to UI transcript as Disco's side
    UIEvent ev;
    ev.type    = UIEvent::Type::TranscriptLine;
    ev.payload = text;
    ev.side    = UIEvent::Side::Disco;
    uiQueue_.Push(ev);

    engine_->Speak(text, interrupt);
}

bool VoiceManager::IsSpeaking() const {
    return engine_->IsSpeaking();
}

void VoiceManager::StartListening() {
    engine_->StartListening();
    UIEvent ev;
    ev.type           = UIEvent::Type::StatusUpdate;
    ev.status.listening = true;
    uiQueue_.Push(ev);
}

void VoiceManager::StopListening() {
    engine_->StopListening();
    UIEvent ev;
    ev.type           = UIEvent::Type::StatusUpdate;
    ev.status.listening = false;
    uiQueue_.Push(ev);
}

void VoiceManager::SetTranscriptCallback(std::function<void(const std::string&, float)> cb) {
    transcriptCb_ = std::move(cb);
}
```

> **Important:** `UIEvent::Type::ASRConfidenceUpdate` may not yet exist in your `UIEvent` enum. Add it now alongside a `float confidence` field in the `UIEvent` struct. The `DebugPanel::UpdateASRConfidence(float)` method should already exist from the UI implementation — if not, add a `wxGauge` update call there.

---

### 2.5 UIEvent Extensions

Open `src/ui/UIEvent.h` and add the following entries if not already present:

```cpp
struct UIEvent {
    enum class Type {
        TranscriptLine,
        StatusUpdate,
        ChecklistStateChange,
        BiosDebugLine,
        IntentTrace,
        LatencyUpdate,
        ASRConfidenceUpdate,    // ← ADD
        TTSStateUpdate          // ← ADD (speaking / idle)
    };

    enum class Side { User, Disco };  // ← ADD if absent

    Type  type;
    Side  side    = Side::User;
    float confidence = 0.0f;    // ← ADD (used by ASRConfidenceUpdate)
    bool  speaking   = false;   // ← ADD (used by TTSStateUpdate)

    std::string payload;

    struct StatusFields {
        bool dcsConnected = false;
        bool micActive    = false;
        bool ttsReady     = false;
        bool listening    = false;
        std::string aircraftName;
        std::string modeName;
    } status;

    struct ChecklistFields {
        // filled in Step 4
    } checklistState;

    struct IntentTraceFields {
        std::string rawText;
        std::string resolvedIntent;
        std::string resolvedAction;
        float score = 0.0f;
    } intentTrace;

    float latencyMs = 0.0f;
};
```

Then update `MainFrame::DispatchUIEvent()` to handle the two new types:

```cpp
case UIEvent::Type::ASRConfidenceUpdate:
    m_debugPanel->UpdateASRConfidence(ev.confidence);
    break;

case UIEvent::Type::TTSStateUpdate:
    m_monitorPanel->SetTTSActive(ev.speaking);
    break;
```

---

### 2.6 Application Startup/Shutdown

Open `src/core/Application.h` and add the `VoiceManager` member:

```cpp
#include "VoiceManager.h"
// ...
private:
    std::unique_ptr<VoiceManager>   voiceManager_;
    // other managers declared later in Steps 3-5
```

Open `src/core/Application.cpp` and implement the real startup sequence:

```cpp
bool Application::Initialize() {
    // 1. Load config (already implemented)
    if (!configManager_->Load()) {
        LOG_WARN("Config load failed; using defaults.");
    }

    // 2. Initialize VoiceManager
    voiceManager_ = std::make_unique<VoiceManager>(uiEventQueue_);
    std::string modelsDir = configManager_->GetModelsDir(); // e.g. "models"
    int micIdx = configManager_->GetMicDeviceIndex();       // -1 = default
    if (!voiceManager_->Initialize(modelsDir, micIdx)) {
        LOG_ERROR("VoiceManager initialization failed. Check models directory: "
                  + modelsDir);
        return false;
    }

    // DCS, Sequence, Checklist, Conversation init in later steps

    // 3. Start listening immediately (or wait for PTT depending on mode)
    if (configManager_->GetInputMode() == InputMode::Continuous) {
        voiceManager_->StartListening();
    }

    return true;
}

void Application::Shutdown() {
    if (voiceManager_) voiceManager_->Shutdown();
    // other shutdowns in later steps
    configManager_->Save();
}
```

---

### 2.7 ConfigPanel — Microphone Enumeration

The `ConfigPanel` currently has a hardcoded or empty mic combo box. Wire it to the real device list.

In `ConfigPanel.cpp`, add a call during panel construction (or during `OnShow()`):

```cpp
void ConfigPanel::PopulateMicDevices() {
    m_micCombo->Clear();
    auto devices = Application::Get().GetVoiceManager().GetMicDevices();
    for (const auto& name : devices) {
        m_micCombo->Append(wxString::FromUTF8(name));
    }
    int savedIdx = Application::Get().GetConfigManager().GetMicDeviceIndex();
    if (savedIdx >= 0 && savedIdx < (int)m_micCombo->GetCount()) {
        m_micCombo->SetSelection(savedIdx);
    } else {
        m_micCombo->SetSelection(0);
    }
}
```

Call `PopulateMicDevices()` from the `ConfigPanel` constructor after the combo is created. Also bind the save button to persist the selection:

```cpp
void ConfigPanel::OnSave(wxCommandEvent&) {
    int idx = m_micCombo->GetSelection();
    Application::Get().GetConfigManager().SetMicDeviceIndex(idx);
    Application::Get().GetVoiceManager().SetMicDevice(idx);
    Application::Get().GetConfigManager().Save();
    wxMessageBox("Settings saved.", "Config", wxOK | wxICON_INFORMATION, this);
}
```

---

### 2.8 Smoke Test — Voice Engine Standalone

Before integrating further, validate LVE works in isolation. Run the standalone test executables that ship with LVE:

```powershell
# Test 1: TTS only
.\build\Release\test_tts.exe
# Expected: Hear "Roger, gear down" through default audio output

# Test 2: ASR only
.\build\Release\test_asr.exe
# Expected: Console prints your spoken words within 500ms

# Test 3: Full loop (speak → ASR → TTS echo)
.\build\Release\test_full.exe
# Expected: Say a phrase, hear it echoed back
```

Do not proceed to 2.9 until all three pass.

---

### 2.9 UI Integration Smoke Test

Launch the full Disco application. Verify:

1. **Application launches without crashing.** The voice engine initialization log line appears.
2. **Monitor tab:** The "Mic" status dot turns green within 2 seconds.
3. **Speak a word.** The transcript area shows a `[You]` line within ~400ms of you finishing.
4. **Config tab:** The microphone combo box shows real device names, not placeholder text.
5. **Debug tab:** The ASR confidence gauge moves when you speak.

If step 3 fails (no transcript), check:
- `models/` directory exists next to the `.exe` and contains non-zero `.onnx` files.
- The `onnxruntime.dll` is present next to the `.exe`.
- The LVE initialize call returned `true` (check the application log).

---

### 2.10 TTS Smoke Test — Disco Speaks

Add a temporary test response at the bottom of `Application::Initialize()` to verify TTS:

```cpp
// TEMPORARY — remove after TTS confirmed working
voiceManager_->Speak("Disco online. Ready for your orders.", false);
```

Launch the app. You should hear the synthesized voice immediately on startup and see a `[Disco]` line appear in the transcript. Remove this line after confirming.

---

### 2.11 Step 2 Task Table

| # | Task | Est. Time | Priority |
|---|------|-----------|----------|
| 1 | Verify LVE models directory populated; run `test_tts` standalone | 30 min | Critical |
| 2 | Add `add_subdirectory(lean_voice_engine)` to root CMake; verify link | 30 min | Critical |
| 3 | Add `ASRConfidenceUpdate` and `TTSStateUpdate` to `UIEvent`; add `Side` enum | 20 min | Critical |
| 4 | Implement `VoiceManager.h/.cpp` wrapper as specified | 1.5 hrs | Critical |
| 5 | Add `voiceManager_` to `Application`; implement real `Initialize/Shutdown` | 1 hr | Critical |
| 6 | Wire transcript callback push to `UIEventQueue` | 30 min | Critical |
| 7 | Implement `ConfigPanel::PopulateMicDevices()` and save handler | 1 hr | High |
| 8 | Add DLL + model copy `POST_BUILD` CMake commands | 20 min | High |
| 9 | Run full UI smoke test (7 verification items in 2.9) | 30 min | Critical |
| 10 | Run TTS smoke test (2.10); remove temp call | 15 min | Critical |
| 11 | Update `DispatchUIEvent` for two new event types | 20 min | High |

**Total estimated time: ~7 hours**

---

### 2.12 Step 2 Completion Criteria

- ✅ Application launches and LVE initializes without error.
- ✅ Spoken words appear in Monitor tab transcript within 500ms of utterance end.
- ✅ `[Disco]` transcript lines appear when `VoiceManager::Speak()` is called.
- ✅ Synthesized voice audio is audible and intelligible.
- ✅ Mic combo box in Config tab lists real audio input devices.
- ✅ ASR confidence gauge in Debug tab responds to speech.
- ✅ No UI thread violations (no calls to `wxWindow` methods from the LVE callback thread).
- ✅ Application shuts down cleanly with no thread hang or crash.

---

---

## Step 3 — DCS BIOS Interface

### 3.0 Overview

The `DCSBIOSInterface` reads live aircraft state from DCS World via the DCS-BIOS UDP export and writes cockpit control changes back via UDP. The UI needs it for:

- **MonitorPanel:** Aircraft name, DCS connection status dot.
- **DebugPanel:** Raw BIOS data stream.
- **SequenceRunner (Step 4):** Writing control values to DCS.

DCS-BIOS communicates over UDP. By default:
- **Export (DCS → app):** Multicast `239.255.50.10`, port `5010`
- **Import (app → DCS):** Unicast `127.0.0.1`, port `7778`

These values must be configurable in `disco_config.json`.

---

### 3.1 DCS-BIOS Protocol Basics

DCS-BIOS uses a binary frame format for export data. Each frame consists of a sync sequence followed by address/data pairs:

```
Sync:  0x55 0x55 0x55 0x55  (4-byte header)
Frame: [2-byte address][2-byte data length][N bytes data]
```

Integer controls (switches, dials) are 2-byte unsigned little-endian values at fixed addresses. String controls (aircraft name) are byte arrays at fixed addresses with a defined max length.

The import direction uses plain ASCII strings:
```
<CONTROL_ID> <VALUE>\n
```
For example: `GEAR_HANDLE 1\n`

A full list of aircraft control IDs and addresses is defined in JSON files included with the DCS-BIOS distribution (`Scripts/DCS-BIOS/doc/json/`).

---

### 3.2 DCSBIOSInterface Architecture

**File:** `src/dcs/DCSBIOSInterface.h`

```cpp
#pragma once
#include <string>
#include <functional>
#include <unordered_map>
#include <thread>
#include <atomic>
#include <cstdint>

// Forward
class UIEventQueue;

// A resolved control value from a received BIOS frame.
struct BIOSValue {
    uint16_t address;
    uint16_t data;
};

class DCSBIOSInterface {
public:
    explicit DCSBIOSInterface(UIEventQueue& queue);
    ~DCSBIOSInterface();

    // Lifecycle
    bool Initialize(const std::string& exportAddr, uint16_t exportPort,
                    const std::string& importAddr, uint16_t importPort);
    void Shutdown();

    // Query current state (thread-safe read after sync)
    uint16_t    GetIntegerValue(uint16_t address) const;
    std::string GetStringValue(uint16_t address, int maxLen) const;
    std::string GetAircraftName() const;
    bool        IsConnected() const;

    // Write a control value to DCS (fires and forgets over UDP)
    // controlId: e.g. "GEAR_HANDLE", value: "1"
    bool SendControl(const std::string& controlId, const std::string& value);

    // Optional: register a callback for a specific address change
    using AddressCallback = std::function<void(uint16_t address, uint16_t data)>;
    void RegisterAddressCallback(uint16_t address, AddressCallback cb);

private:
    void ReceiverThread();
    void ProcessFrame(const uint8_t* buf, size_t len);
    void UpdateConnectionStatus(bool connected);

    UIEventQueue& uiQueue_;

    // State mirror: address → 16-bit value
    mutable std::mutex             stateMutex_;
    std::unordered_map<uint16_t, uint16_t> state_;
    std::string                    aircraftName_;
    std::atomic<bool>              connected_{ false };

    // Callbacks
    std::unordered_map<uint16_t, AddressCallback> callbacks_;

    // Sockets
    std::atomic<bool>   running_{ false };
    std::thread         recvThread_;

    // Platform socket handle (use SOCKET on Windows, int on Linux)
#ifdef _WIN32
    uintptr_t recvSocket_{ ~0ULL };  // INVALID_SOCKET
    uintptr_t sendSocket_{ ~0ULL };
#else
    int recvSocket_{ -1 };
    int sendSocket_{ -1 };
#endif

    std::string importAddr_;
    uint16_t    importPort_{ 7778 };

    // Timeout tracking
    std::chrono::steady_clock::time_point lastFrameTime_;
    static constexpr auto kTimeoutMs = std::chrono::milliseconds(2000);
};
```

---

### 3.3 Socket Initialization

**File:** `src/dcs/DCSBIOSInterface.cpp` — `Initialize()` implementation

```cpp
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
using SocketHandle = SOCKET;
static const SocketHandle kInvalidSocket = INVALID_SOCKET;
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
using SocketHandle = int;
static const SocketHandle kInvalidSocket = -1;
#endif

bool DCSBIOSInterface::Initialize(const std::string& exportAddr, uint16_t exportPort,
                                   const std::string& importAddr, uint16_t importPort)
{
    importAddr_ = importAddr;
    importPort_ = importPort;

#ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif

    // ── Receive socket (UDP multicast) ──────────────────────────────────────
    SocketHandle sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == kInvalidSocket) return false;

    // Allow multiple apps to bind same port
    int reuse = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    sockaddr_in local{};
    local.sin_family      = AF_INET;
    local.sin_port        = htons(exportPort);
    local.sin_addr.s_addr = INADDR_ANY;
    if (bind(sock, reinterpret_cast<sockaddr*>(&local), sizeof(local)) != 0) {
        return false;
    }

    // Join multicast group (239.255.50.10 is DCS-BIOS default)
    ip_mreq mreq{};
    inet_pton(AF_INET, exportAddr.c_str(), &mreq.imr_multiaddr);
    mreq.imr_interface.s_addr = INADDR_ANY;
    setsockopt(sock, IPPROTO_IP, IP_ADD_MEMBERSHIP,
               reinterpret_cast<const char*>(&mreq), sizeof(mreq));

    // 500ms receive timeout so the thread can check running_ regularly
    DWORD timeout = 500;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
               reinterpret_cast<const char*>(&timeout), sizeof(timeout));

    recvSocket_ = static_cast<uintptr_t>(sock);

    // ── Send socket ─────────────────────────────────────────────────────────
    SocketHandle ssock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (ssock == kInvalidSocket) return false;
    sendSocket_ = static_cast<uintptr_t>(ssock);

    // ── Start receiver thread ────────────────────────────────────────────────
    running_ = true;
    recvThread_ = std::thread(&DCSBIOSInterface::ReceiverThread, this);

    return true;
}
```

---

### 3.4 Receiver Thread & Frame Parser

```cpp
void DCSBIOSInterface::ReceiverThread() {
    constexpr size_t kBufSize = 65536;
    std::vector<uint8_t> buf(kBufSize);

    while (running_) {
        int n = recv(static_cast<SocketHandle>(recvSocket_),
                     reinterpret_cast<char*>(buf.data()),
                     static_cast<int>(kBufSize), 0);

        if (n <= 0) {
            // Timeout or error — check connection watchdog
            auto now = std::chrono::steady_clock::now();
            if (connected_ &&
                (now - lastFrameTime_) > kTimeoutMs)
            {
                UpdateConnectionStatus(false);
            }
            continue;
        }

        lastFrameTime_ = std::chrono::steady_clock::now();
        if (!connected_) {
            UpdateConnectionStatus(true);
        }
        ProcessFrame(buf.data(), static_cast<size_t>(n));
    }
}

// DCS-BIOS binary protocol parser
void DCSBIOSInterface::ProcessFrame(const uint8_t* buf, size_t len) {
    constexpr uint8_t kSync[4] = { 0x55, 0x55, 0x55, 0x55 };
    size_t i = 0;

    while (i + 4 <= len) {
        // Search for sync word
        if (std::memcmp(&buf[i], kSync, 4) == 0) {
            i += 4;
            continue;
        }

        // Need at least 4 bytes for address + count
        if (i + 4 > len) break;

        uint16_t address = static_cast<uint16_t>(buf[i]) |
                           (static_cast<uint16_t>(buf[i+1]) << 8);
        uint16_t count   = static_cast<uint16_t>(buf[i+2]) |
                           (static_cast<uint16_t>(buf[i+3]) << 8);
        i += 4;

        if (i + count > len) break;

        {
            std::lock_guard<std::mutex> lk(stateMutex_);
            for (uint16_t j = 0; j + 1 < count; j += 2) {
                uint16_t addr = address + j;
                uint16_t data = static_cast<uint16_t>(buf[i + j]) |
                                (static_cast<uint16_t>(buf[i + j + 1]) << 8);
                state_[addr] = data;

                // Fire registered callbacks
                auto it = callbacks_.find(addr);
                if (it != callbacks_.end()) {
                    it->second(addr, data);
                }
            }

            // Extract aircraft name (DCS-BIOS address 0x0000, 24 bytes)
            if (address == 0x0000 && count >= 24) {
                char name[25] = {};
                std::memcpy(name, &buf[i], std::min<uint16_t>(count, 24));
                aircraftName_ = std::string(name);
            }
        }

        // Push raw hex line to DebugPanel
        UIEvent dbg;
        dbg.type    = UIEvent::Type::BiosDebugLine;
        dbg.payload = "0x" + ToHex(address) + " [" + std::to_string(count) + "b]";
        uiQueue_.Push(dbg);

        i += count;
    }
}
```

> **Helper:** Add `ToHex(uint16_t)` as a local static function that returns a 4-character uppercase hex string.

---

### 3.5 UpdateConnectionStatus

```cpp
void DCSBIOSInterface::UpdateConnectionStatus(bool connected) {
    connected_ = connected;

    UIEvent ev;
    ev.type                  = UIEvent::Type::StatusUpdate;
    ev.status.dcsConnected   = connected;
    ev.status.aircraftName   = connected ? GetAircraftName() : "---";
    uiQueue_.Push(ev);
}
```

---

### 3.6 SendControl (App → DCS)

```cpp
bool DCSBIOSInterface::SendControl(const std::string& controlId,
                                   const std::string& value)
{
    if (sendSocket_ == static_cast<uintptr_t>(kInvalidSocket)) return false;

    std::string msg = controlId + " " + value + "\n";

    sockaddr_in dest{};
    dest.sin_family = AF_INET;
    dest.sin_port   = htons(importPort_);
    inet_pton(AF_INET, importAddr_.c_str(), &dest.sin_addr);

    int sent = sendto(static_cast<SocketHandle>(sendSocket_),
                      msg.c_str(), static_cast<int>(msg.size()), 0,
                      reinterpret_cast<const sockaddr*>(&dest), sizeof(dest));
    return sent == static_cast<int>(msg.size());
}
```

---

### 3.7 Application Integration

Add `DCSBIOSInterface` to `Application`:

```cpp
// Application.h
#include "dcs/DCSBIOSInterface.h"
// ...
private:
    std::unique_ptr<DCSBIOSInterface> dcsBios_;
```

In `Application::Initialize()`, after `voiceManager_` init:

```cpp
// Initialize DCS-BIOS
dcsBios_ = std::make_unique<DCSBIOSInterface>(uiEventQueue_);
std::string exportAddr = configManager_->Get("dcs.export_addr", "239.255.50.10");
uint16_t exportPort    = configManager_->GetInt("dcs.export_port", 5010);
std::string importAddr = configManager_->Get("dcs.import_addr", "127.0.0.1");
uint16_t importPort    = configManager_->GetInt("dcs.import_port", 7778);

if (!dcsBios_->Initialize(exportAddr, exportPort, importAddr, importPort)) {
    LOG_WARN("DCSBIOSInterface init failed — DCS connectivity unavailable.");
    // Non-fatal: app can run without DCS
}
```

In `Application::Shutdown()`:

```cpp
if (dcsBios_) dcsBios_->Shutdown();
```

Expose a getter for use by SequenceRunner in Step 4:

```cpp
// Application.h
DCSBIOSInterface* GetDCSBIOS() { return dcsBios_.get(); }
```

---

### 3.8 Aircraft Name Polling

The aircraft name updates whenever DCS sends address `0x0000`. But the UI also needs to show it on first connect. Add a periodic name sync inside the `wxTimer` drain on `MainFrame`:

```cpp
void MainFrame::OnUpdateTimer(wxTimerEvent&) {
    // Drain UIEventQueue (existing code)
    UIEvent ev;
    while (g_uiEventQueue.TryPop(ev)) {
        DispatchUIEvent(ev);
    }

    // Sync aircraft name from DCS if connected
    auto* dcs = Application::Get().GetDCSBIOS();
    if (dcs && dcs->IsConnected()) {
        std::string name = dcs->GetAircraftName();
        if (name != lastKnownAircraft_) {
            lastKnownAircraft_ = name;
            m_monitorPanel->UpdateAircraft(wxString::FromUTF8(name));
        }
    }
}
```

Declare `std::string lastKnownAircraft_` as a private member of `MainFrame`.

---

### 3.9 Config — DCS Settings

Add DCS connection parameters to `disco_config.json`:

```json
{
    "dcs": {
        "export_addr": "239.255.50.10",
        "export_port": 5010,
        "import_addr": "127.0.0.1",
        "import_port": 7778
    }
}
```

Update `ConfigManager::Load()` to read these four values.

---

### 3.10 DCS Smoke Test

With DCS World running and DCS-BIOS installed and active:

1. Launch Disco. Within 3 seconds, the DCS status dot on Monitor tab should turn green.
2. The aircraft name (e.g., "F-4E-45MC") should appear in the aircraft label.
3. Open the Debug tab. The BIOS stream text box should be scrolling with address/count lines.
4. Kill DCS or exit the mission. Within 2 seconds, the DCS dot should turn red.
5. Relaunch DCS. The dot should recover to green automatically.

Without DCS running:
- Application should still launch and be functional.
- DCS dot shows red/disconnected.
- No crash or hang.

---

### 3.11 Step 3 Task Table

| # | Task | Est. Time | Priority |
|---|------|-----------|----------|
| 1 | Add `DCSBIOSInterface.h/.cpp` with socket init and receiver thread | 2 hrs | Critical |
| 2 | Implement binary frame parser (`ProcessFrame`) | 1.5 hrs | Critical |
| 3 | Implement `SendControl()` (UDP write) | 30 min | Critical |
| 4 | Implement `UpdateConnectionStatus()` pushing `UIEvent::StatusUpdate` | 30 min | High |
| 5 | Add `dcsBios_` to `Application`; implement init/shutdown | 45 min | Critical |
| 6 | Wire aircraft name polling into `MainFrame::OnUpdateTimer()` | 30 min | High |
| 7 | Add DCS config keys to `disco_config.json` and `ConfigManager::Load()` | 20 min | High |
| 8 | Run DCS smoke test (5 items in 3.10) | 30 min | Critical |
| 9 | Verify BIOS stream scrolling in Debug tab under active DCS | 20 min | High |
| 10 | Verify disconnect/reconnect cycle produces correct status dot transitions | 20 min | High |

**Total estimated time: ~7 hours**

---

### 3.12 Step 3 Completion Criteria

- ✅ DCS status dot reflects live connection state within 2 seconds of change.
- ✅ Aircraft name displayed correctly for F-4E and F-14 (validate with both).
- ✅ Debug tab BIOS stream scrolls when DCS is running.
- ✅ `SendControl("GEAR_HANDLE", "1")` causes gear handle animation in DCS (manual test from Debug tab command entry, wired in Step 5).
- ✅ Application launches and operates normally when DCS is not running.
- ✅ Receiver thread terminates cleanly during `Shutdown()` with no hang.
- ✅ No memory leaks or socket leaks on repeated connect/disconnect cycles.

---

## Common Pitfalls

### Voice Engine

**LVE callback fires on a background audio thread.** Never call any `wxWindow` method from inside the transcript callback. The `UIEventQueue::Push()` call is safe; the timer drain on the main thread does the actual widget update.

**Models directory path.** On Windows, relative paths are resolved from the working directory of the process, which is usually the directory containing the `.exe`. The `POST_BUILD` copy command in CMake ensures the models folder is there. If you launch from Visual Studio, verify the working directory in the project's debug settings matches the output folder.

**ONNX Runtime version mismatch.** LVE was built and validated with a specific ONNX Runtime version. If you update ONNX Runtime independently, model loading will silently fail or produce garbage output. Pin to the version tested with LVE.

**TTS latency spike on first call.** ONNX sessions have a warm-up cost. The first `Speak()` call may take 800ms even if subsequent calls are <200ms. Issue the startup greeting line early in `Initialize()` to pay this cost before the user begins interacting.

### DCS BIOS

**WSAStartup not called.** On Windows, all Winsock calls fail silently if `WSAStartup` has not been called on the process. Call it once in `DCSBIOSInterface::Initialize()` and `WSACleanup()` in `Shutdown()`. If WSAStartup was already called elsewhere, the extra call is harmless (reference-counted).

**Multicast join fails on VPN.** If the development machine has an active VPN, `IP_ADD_MEMBERSHIP` may bind to the VPN interface instead of the loopback/LAN interface. Specify the interface explicitly using the LAN adapter's IP address in `imr_interface` if this is a problem.

**Sync byte false positive.** The sequence `0x55 0x55 0x55 0x55` can appear in data payloads. The reference DCS-BIOS parser uses a state machine to handle this correctly — implement a proper sync state machine rather than a naive `memcmp` scan if you see address corruption in the debug stream.

**`SendControl` order sensitivity.** Some DCS-BIOS controls require a specific sequence (e.g., momentary switches need `1` followed by `0` with a 50ms gap). The `SequenceRunner` in Step 4 handles this via timed steps; `SendControl` itself is fire-and-forget.

---

*End of Part 1 — continues in IMPL_PLAN_PART2_Sequencer_Conversation.md*

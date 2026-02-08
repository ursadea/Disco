# Subsystem 02: UI Layer (Nuklear)

## Overview

The UI Layer provides visual feedback and controls using Nuklear, an immediate-mode GUI library. It's minimal, lightweight, and displays system status without interfering with gameplay. The UI is read-only access to system state—it contains zero business logic.

## Responsibilities

1. Display active aircraft and mode
2. Show system status (DCS connection, ASR/TTS state)
3. Audio level visualization (mic input, speech output)
4. Device selection (microphone, speakers, voices)
5. Mode switching interface
6. Debug/telemetry views
7. Settings configuration

## Key Components

### 1. Nuklear Integration

**Purpose:** Embed Nuklear immediate-mode UI

**Setup:**
```cpp
#define NK_INCLUDE_FIXED_TYPES
#define NK_INCLUDE_STANDARD_IO
#define NK_INCLUDE_STANDARD_VARARGS
#define NK_INCLUDE_DEFAULT_ALLOCATOR
#define NK_INCLUDE_VERTEX_BUFFER_OUTPUT
#define NK_INCLUDE_FONT_BAKING
#define NK_INCLUDE_DEFAULT_FONT
#define NK_IMPLEMENTATION
#define NK_GDI_IMPLEMENTATION
#include "nuklear.h"
#include "nuklear_gdi.h"

class NuklearUI {
public:
    NuklearUI(HWND window_handle);
    ~NuklearUI();
    
    bool Initialize();
    void Shutdown();
    
    void BeginFrame();
    void EndFrame();
    void Render();
    
    nk_context* GetContext() { return &ctx_; }
    
private:
    HWND window_;
    nk_context ctx_;
    GdiFont* font_;
    HDC window_dc_;
};
```

**Initialization:**
```cpp
bool NuklearUI::Initialize() {
    window_dc_ = GetDC(window_);
    
    // Initialize Nuklear GDI
    font_ = nk_gdifont_create("Arial", 14);
    nk_gdi_init(&ctx_, font_, window_dc_, 800, 600);
    
    LOG_INFO("Nuklear UI initialized");
    return true;
}

void NuklearUI::BeginFrame() {
    nk_input_begin(&ctx_);
    
    // Process Windows messages for input
    MSG msg;
    while (PeekMessage(&msg, window_, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_KEYDOWN || msg.message == WM_KEYUP ||
            msg.message == WM_LBUTTONDOWN || msg.message == WM_LBUTTONUP ||
            msg.message == WM_RBUTTONDOWN || msg.message == WM_RBUTTONUP ||
            msg.message == WM_MOUSEMOVE) {
            nk_gdi_handle_event(&msg);
        }
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    
    nk_input_end(&ctx_);
}

void NuklearUI::Render() {
    nk_gdi_render(nk_rgb(30, 30, 30));
}
```

### 2. Main Window Layout

**Purpose:** Primary UI displaying system status

**Interface:**
```cpp
class MainWindow {
public:
    MainWindow(NuklearUI& ui, Application& app);
    
    void Render();
    
private:
    void RenderStatusPanel();
    void RenderAircraftPanel();
    void RenderModePanel();
    void RenderAudioPanel();
    void RenderDebugPanel();
    
    NuklearUI& ui_;
    Application& app_;
    
    bool show_debug_panel_;
    bool show_settings_window_;
};
```

**Layout:**
```cpp
void MainWindow::Render() {
    nk_context* ctx = ui_.GetContext();
    
    // Main window (fixed position, overlay style)
    if (nk_begin(ctx, "Jester Control", nk_rect(10, 10, 400, 500),
                 NK_WINDOW_BORDER | NK_WINDOW_MOVABLE | NK_WINDOW_SCALABLE |
                 NK_WINDOW_MINIMIZABLE | NK_WINDOW_TITLE)) {
        
        RenderStatusPanel();
        nk_layout_row_dynamic(ctx, 10, 1);  // Spacer
        
        RenderAircraftPanel();
        nk_layout_row_dynamic(ctx, 10, 1);
        
        RenderModePanel();
        nk_layout_row_dynamic(ctx, 10, 1);
        
        RenderAudioPanel();
        
        if (show_debug_panel_) {
            nk_layout_row_dynamic(ctx, 10, 1);
            RenderDebugPanel();
        }
        
        // Bottom controls
        nk_layout_row_dynamic(ctx, 30, 2);
        if (nk_button_label(ctx, "Settings")) {
            show_settings_window_ = true;
        }
        if (nk_button_label(ctx, show_debug_panel_ ? "Hide Debug" : "Show Debug")) {
            show_debug_panel_ = !show_debug_panel_;
        }
    }
    nk_end(ctx);
    
    // Settings window (separate, shown on demand)
    if (show_settings_window_) {
        RenderSettingsWindow();
    }
}
```

**Status Panel:**
```cpp
void MainWindow::RenderStatusPanel() {
    nk_context* ctx = ui_.GetContext();
    
    if (nk_tree_push(ctx, NK_TREE_TAB, "System Status", NK_MAXIMIZED)) {
        nk_layout_row_dynamic(ctx, 20, 2);
        
        // DCS Connection
        bool dcs_connected = app_.GetDCSManager().IsConnected();
        nk_label(ctx, "DCS-BIOS:", NK_TEXT_LEFT);
        nk_label_colored(ctx, dcs_connected ? "Connected" : "Disconnected",
                        NK_TEXT_LEFT,
                        dcs_connected ? nk_rgb(0, 255, 0) : nk_rgb(255, 0, 0));
        
        // ASR Status
        bool asr_ready = app_.GetASRManager().GetEngine()->IsReady();
        nk_label(ctx, "ASR Engine:", NK_TEXT_LEFT);
        nk_label_colored(ctx, asr_ready ? "Ready" : "Not Ready",
                        NK_TEXT_LEFT,
                        asr_ready ? nk_rgb(0, 255, 0) : nk_rgb(255, 128, 0));
        
        // TTS Status
        bool tts_ready = app_.GetTTSManager().GetEngine()->IsReady();
        nk_label(ctx, "TTS Engine:", NK_TEXT_LEFT);
        nk_label_colored(ctx, tts_ready ? "Ready" : "Not Ready",
                        NK_TEXT_LEFT,
                        tts_ready ? nk_rgb(0, 255, 0) : nk_rgb(255, 128, 0));
        
        // Activity indicators
        bool is_listening = app_.GetASRManager().IsActive();
        nk_label(ctx, "Listening:", NK_TEXT_LEFT);
        nk_label_colored(ctx, is_listening ? "ACTIVE" : "Idle",
                        NK_TEXT_LEFT,
                        is_listening ? nk_rgb(255, 255, 0) : nk_rgb(128, 128, 128));
        
        bool is_speaking = app_.GetTTSManager().IsSpeaking();
        nk_label(ctx, "Speaking:", NK_TEXT_LEFT);
        nk_label_colored(ctx, is_speaking ? "ACTIVE" : "Idle",
                        NK_TEXT_LEFT,
                        is_speaking ? nk_rgb(255, 255, 0) : nk_rgb(128, 128, 128));
        
        nk_tree_pop(ctx);
    }
}
```

**Aircraft Panel:**
```cpp
void MainWindow::RenderAircraftPanel() {
    nk_context* ctx = ui_.GetContext();
    
    if (nk_tree_push(ctx, NK_TREE_TAB, "Aircraft", NK_MAXIMIZED)) {
        std::string current_aircraft = app_.GetDCSManager().GetCurrentAircraft();
        
        nk_layout_row_dynamic(ctx, 20, 2);
        nk_label(ctx, "Active Aircraft:", NK_TEXT_LEFT);
        nk_label(ctx, current_aircraft.c_str(), NK_TEXT_LEFT);
        
        // Aircraft module info
        auto* module = app_.GetAircraftModule(current_aircraft);
        if (module) {
            nk_label(ctx, "Module Version:", NK_TEXT_LEFT);
            nk_label(ctx, module->GetVersion().c_str(), NK_TEXT_LEFT);
            
            nk_label(ctx, "Loaded Commands:", NK_TEXT_LEFT);
            nk_label(ctx, std::to_string(module->GetCommandCount()).c_str(), NK_TEXT_LEFT);
        }
        
        nk_tree_pop(ctx);
    }
}
```

**Mode Panel:**
```cpp
void MainWindow::RenderModePanel() {
    nk_context* ctx = ui_.GetContext();
    
    if (nk_tree_push(ctx, NK_TREE_TAB, "Operational Mode", NK_MAXIMIZED)) {
        std::string current_mode = app_.GetModeController().GetActiveModeName();
        
        nk_layout_row_dynamic(ctx, 20, 1);
        nk_label(ctx, ("Current: " + current_mode).c_str(), NK_TEXT_LEFT);
        
        // Mode selection buttons
        nk_layout_row_dynamic(ctx, 30, 2);
        
        if (nk_button_label(ctx, "Direct Control")) {
            app_.GetModeController().SwitchMode("direct_control");
        }
        if (nk_button_label(ctx, "Sequence")) {
            app_.GetModeController().SwitchMode("sequence");
        }
        if (nk_button_label(ctx, "Checklist")) {
            app_.GetModeController().SwitchMode("checklist");
        }
        if (nk_button_label(ctx, "Crew Command")) {
            app_.GetModeController().SwitchMode("crew_command");
        }
        if (nk_button_label(ctx, "Training")) {
            app_.GetModeController().SwitchMode("training");
        }
        
        nk_tree_pop(ctx);
    }
}
```

**Audio Panel:**
```cpp
void MainWindow::RenderAudioPanel() {
    nk_context* ctx = ui_.GetContext();
    
    if (nk_tree_push(ctx, NK_TREE_TAB, "Audio", NK_MAXIMIZED)) {
        // Input level visualization
        float input_level = app_.GetAudioManager().GetInputLevel();
        
        nk_layout_row_dynamic(ctx, 20, 1);
        nk_label(ctx, "Microphone Input:", NK_TEXT_LEFT);
        
        nk_layout_row_dynamic(ctx, 25, 1);
        nk_progress(ctx, (nk_size)(input_level * 100), 100, NK_FIXED);
        
        // Volume control
        static float tts_volume = 1.0f;
        nk_layout_row_dynamic(ctx, 20, 1);
        nk_label(ctx, "TTS Volume:", NK_TEXT_LEFT);
        
        nk_layout_row_dynamic(ctx, 25, 1);
        if (nk_slider_float(ctx, 0.0f, &tts_volume, 1.0f, 0.01f)) {
            app_.GetAudioManager().SetOutputVolume(tts_volume);
        }
        
        // PTT indicator
        nk_layout_row_dynamic(ctx, 20, 1);
        bool ptt_active = app_.GetASRManager().IsActive();
        nk_label_colored(ctx, 
                        ptt_active ? "PTT: PRESSED" : "PTT: Released",
                        NK_TEXT_CENTERED,
                        ptt_active ? nk_rgb(255, 255, 0) : nk_rgb(128, 128, 128));
        
        nk_tree_pop(ctx);
    }
}
```

**Debug Panel:**
```cpp
void MainWindow::RenderDebugPanel() {
    nk_context* ctx = ui_.GetContext();
    
    if (nk_tree_push(ctx, NK_TREE_TAB, "Debug Info", NK_MINIMIZED)) {
        auto& conversation = app_.GetConversationManager();
        
        // Recent conversation history
        nk_layout_row_dynamic(ctx, 20, 1);
        nk_label(ctx, "Recent Conversation:", NK_TEXT_LEFT);
        
        auto history = conversation.GetContext().GetRecentHistory(5);
        for (const auto& [speaker, text] : history) {
            nk_layout_row_dynamic(ctx, 0, 1);  // Auto height
            std::string prefix = (speaker == ConversationContext::Speaker::PILOT) ? "Pilot: " : "Crew: ";
            nk_label_wrap(ctx, (prefix + text).c_str());
        }
        
        // Last ASR result
        nk_layout_row_dynamic(ctx, 20, 1);
        nk_label(ctx, "Last ASR Result:", NK_TEXT_LEFT);
        
        auto last_asr = app_.GetLastASRResult();
        if (last_asr.IsValid()) {
            nk_layout_row_dynamic(ctx, 20, 2);
            nk_label(ctx, "Text:", NK_TEXT_LEFT);
            nk_label_wrap(ctx, last_asr.text.c_str());
            
            nk_label(ctx, "Confidence:", NK_TEXT_LEFT);
            nk_label(ctx, std::to_string(last_asr.confidence).c_str(), NK_TEXT_LEFT);
            
            nk_label(ctx, "Processing Time:", NK_TEXT_LEFT);
            nk_label(ctx, (std::to_string(last_asr.processing_time.count()) + "ms").c_str(), 
                    NK_TEXT_LEFT);
        }
        
        // Performance stats
        nk_layout_row_dynamic(ctx, 20, 1);
        nk_label(ctx, "Performance:", NK_TEXT_LEFT);
        
        nk_layout_row_dynamic(ctx, 20, 2);
        nk_label(ctx, "FPS:", NK_TEXT_LEFT);
        nk_label(ctx, std::to_string(app_.GetCurrentFPS()).c_str(), NK_TEXT_LEFT);
        
        nk_label(ctx, "Frame Time:", NK_TEXT_LEFT);
        nk_label(ctx, (std::to_string(app_.GetFrameTime()) + "ms").c_str(), NK_TEXT_LEFT);
        
        nk_tree_pop(ctx);
    }
}
```

### 3. Settings Window

**Purpose:** Configure system parameters

**Interface:**
```cpp
class SettingsWindow {
public:
    SettingsWindow(NuklearUI& ui, Application& app);
    
    void Render();
    bool IsOpen() const { return is_open_; }
    void Close() { is_open_ = false; }
    
private:
    void RenderAudioSettings();
    void RenderASRSettings();
    void RenderTTSSettings();
    void RenderGeneralSettings();
    
    NuklearUI& ui_;
    Application& app_;
    bool is_open_;
    
    // Temporary settings (applied on "Save")
    struct Settings {
        int input_device_id;
        int output_device_id;
        std::string asr_model;
        std::string tts_voice;
        float tts_rate;
        int ptt_key;
    } temp_settings_;
};
```

**Implementation:**
```cpp
void SettingsWindow::Render() {
    if (!is_open_) return;
    
    nk_context* ctx = ui_.GetContext();
    
    if (nk_begin(ctx, "Settings", nk_rect(50, 50, 500, 400),
                 NK_WINDOW_BORDER | NK_WINDOW_MOVABLE | NK_WINDOW_SCALABLE |
                 NK_WINDOW_CLOSABLE | NK_WINDOW_TITLE)) {
        
        // Tabs for different settings categories
        static int active_tab = 0;
        
        nk_layout_row_dynamic(ctx, 30, 4);
        if (nk_button_label(ctx, "General")) active_tab = 0;
        if (nk_button_label(ctx, "Audio")) active_tab = 1;
        if (nk_button_label(ctx, "ASR")) active_tab = 2;
        if (nk_button_label(ctx, "TTS")) active_tab = 3;
        
        nk_layout_row_dynamic(ctx, 5, 1);  // Spacer
        
        switch (active_tab) {
            case 0: RenderGeneralSettings(); break;
            case 1: RenderAudioSettings(); break;
            case 2: RenderASRSettings(); break;
            case 3: RenderTTSSettings(); break;
        }
        
        // Bottom buttons
        nk_layout_row_dynamic(ctx, 30, 2);
        if (nk_button_label(ctx, "Save")) {
            ApplySettings();
            is_open_ = false;
        }
        if (nk_button_label(ctx, "Cancel")) {
            is_open_ = false;
        }
    }
    else {
        is_open_ = false;
    }
    nk_end(ctx);
}

void SettingsWindow::RenderAudioSettings() {
    nk_context* ctx = ui_.GetContext();
    
    nk_layout_row_dynamic(ctx, 20, 1);
    nk_label(ctx, "Input Device:", NK_TEXT_LEFT);
    
    // Input device dropdown
    auto input_devices = app_.GetAudioManager().GetInputDevices();
    
    nk_layout_row_dynamic(ctx, 25, 1);
    static int selected_input = 0;
    if (nk_combo_begin_label(ctx, input_devices[selected_input].name.c_str(),
                             nk_vec2(nk_widget_width(ctx), 200))) {
        nk_layout_row_dynamic(ctx, 25, 1);
        for (size_t i = 0; i < input_devices.size(); ++i) {
            if (nk_combo_item_label(ctx, input_devices[i].name.c_str(), NK_TEXT_LEFT)) {
                selected_input = i;
                temp_settings_.input_device_id = input_devices[i].id;
            }
        }
        nk_combo_end(ctx);
    }
    
    // Output device dropdown
    nk_layout_row_dynamic(ctx, 20, 1);
    nk_label(ctx, "Output Device:", NK_TEXT_LEFT);
    
    auto output_devices = app_.GetAudioManager().GetOutputDevices();
    
    nk_layout_row_dynamic(ctx, 25, 1);
    static int selected_output = 0;
    if (nk_combo_begin_label(ctx, output_devices[selected_output].name.c_str(),
                             nk_vec2(nk_widget_width(ctx), 200))) {
        nk_layout_row_dynamic(ctx, 25, 1);
        for (size_t i = 0; i < output_devices.size(); ++i) {
            if (nk_combo_item_label(ctx, output_devices[i].name.c_str(), NK_TEXT_LEFT)) {
                selected_output = i;
                temp_settings_.output_device_id = output_devices[i].id;
            }
        }
        nk_combo_end(ctx);
    }
    
    // PTT key configuration
    nk_layout_row_dynamic(ctx, 20, 1);
    nk_label(ctx, "Push-to-Talk Key:", NK_TEXT_LEFT);
    
    nk_layout_row_dynamic(ctx, 30, 1);
    if (nk_button_label(ctx, "Click to set...")) {
        // Enter key capture mode
        // (Implementation: wait for key press, update temp_settings_.ptt_key)
    }
}

void SettingsWindow::RenderTTSSettings() {
    nk_context* ctx = ui_.GetContext();
    
    // Voice selection
    nk_layout_row_dynamic(ctx, 20, 1);
    nk_label(ctx, "Crew Voice:", NK_TEXT_LEFT);
    
    auto voices = app_.GetTTSManager().GetAvailableVoices();
    
    nk_layout_row_dynamic(ctx, 25, 1);
    static int selected_voice = 0;
    if (nk_combo_begin_label(ctx, voices[selected_voice].c_str(),
                             nk_vec2(nk_widget_width(ctx), 200))) {
        nk_layout_row_dynamic(ctx, 25, 1);
        for (size_t i = 0; i < voices.size(); ++i) {
            if (nk_combo_item_label(ctx, voices[i].c_str(), NK_TEXT_LEFT)) {
                selected_voice = i;
                temp_settings_.tts_voice = voices[i];
            }
        }
        nk_combo_end(ctx);
    }
    
    // Speaking rate
    nk_layout_row_dynamic(ctx, 20, 1);
    nk_label(ctx, "Speaking Rate:", NK_TEXT_LEFT);
    
    nk_layout_row_dynamic(ctx, 25, 1);
    nk_slider_float(ctx, 0.5f, &temp_settings_.tts_rate, 2.0f, 0.1f);
    
    nk_layout_row_dynamic(ctx, 20, 1);
    nk_labelf(ctx, NK_TEXT_CENTERED, "%.1fx", temp_settings_.tts_rate);
    
    // Test button
    nk_layout_row_dynamic(ctx, 30, 1);
    if (nk_button_label(ctx, "Test Voice")) {
        TTSRequest test;
        test.text = "Roger, testing voice synthesis";
        test.voice_id = temp_settings_.tts_voice;
        test.rate = temp_settings_.tts_rate;
        app_.GetTTSManager().SpeakWithPriority(test);
    }
}
```

### 4. Minimal Overlay Mode

**Purpose:** Minimal HUD for in-flight use

**Interface:**
```cpp
class MinimalOverlay {
public:
    MinimalOverlay(NuklearUI& ui, Application& app);
    
    void Render();
    void Toggle() { enabled_ = !enabled_; }
    bool IsEnabled() const { return enabled_; }
    
private:
    NuklearUI& ui_;
    Application& app_;
    bool enabled_;
};
```

**Implementation:**
```cpp
void MinimalOverlay::Render() {
    if (!enabled_) return;
    
    nk_context* ctx = ui_.GetContext();
    
    // Small overlay in corner
    if (nk_begin(ctx, "Jester", nk_rect(10, 10, 200, 100),
                 NK_WINDOW_BORDER | NK_WINDOW_NO_SCROLLBAR)) {
        
        nk_layout_row_dynamic(ctx, 20, 1);
        
        // Mode indicator
        std::string mode = app_.GetModeController().GetActiveModeName();
        nk_label(ctx, ("Mode: " + mode).c_str(), NK_TEXT_LEFT);
        
        // Activity indicator
        bool listening = app_.GetASRManager().IsActive();
        bool speaking = app_.GetTTSManager().IsSpeaking();
        
        struct nk_color color;
        if (speaking) {
            color = nk_rgb(0, 255, 0);  // Green = speaking
            nk_label_colored(ctx, "● Speaking", NK_TEXT_LEFT, color);
        } else if (listening) {
            color = nk_rgb(255, 255, 0);  // Yellow = listening
            nk_label_colored(ctx, "● Listening", NK_TEXT_LEFT, color);
        } else {
            color = nk_rgb(128, 128, 128);  // Gray = idle
            nk_label_colored(ctx, "○ Idle", NK_TEXT_LEFT, color);
        }
        
        // Last recognized text
        auto last_asr = app_.GetLastASRResult();
        if (last_asr.IsValid()) {
            nk_layout_row_dynamic(ctx, 0, 1);
            nk_label_wrap(ctx, ("\"" + last_asr.text + "\"").c_str());
        }
    }
    nk_end(ctx);
}
```

### 5. UI Manager

**Purpose:** Coordinate all UI components

**Interface:**
```cpp
class UIManager {
public:
    UIManager(Application& app);
    ~UIManager();
    
    bool Initialize(HWND window_handle);
    void Shutdown();
    
    void Update();
    void Render();
    
    void ToggleMainWindow();
    void ToggleOverlay();
    void ShowSettings();
    
private:
    Application& app_;
    
    std::unique_ptr<NuklearUI> nuklear_;
    std::unique_ptr<MainWindow> main_window_;
    std::unique_ptr<SettingsWindow> settings_window_;
    std::unique_ptr<MinimalOverlay> overlay_;
    
    bool show_main_window_;
    bool show_overlay_;
};
```

**Implementation:**
```cpp
void UIManager::Update() {
    nuklear_->BeginFrame();
    
    // Render active windows
    if (show_main_window_) {
        main_window_->Render();
    }
    
    if (show_overlay_) {
        overlay_->Render();
    }
    
    if (settings_window_->IsOpen()) {
        settings_window_->Render();
    }
}

void UIManager::Render() {
    nuklear_->EndFrame();
    nuklear_->Render();
}
```

## Integration with Application

**In Application main loop:**
```cpp
int Application::Run() {
    state_ = ApplicationState::RUNNING;
    
    auto last_frame_time = std::chrono::steady_clock::now();
    
    while (state_ == ApplicationState::RUNNING) {
        auto current_time = std::chrono::steady_clock::now();
        auto delta = std::chrono::duration_cast<std::chrono::milliseconds>(
            current_time - last_frame_time).count();
        last_frame_time = current_time;
        
        // Update UI
        ui_manager_->Update();
        
        // Render UI
        ui_manager_->Render();
        
        // Frame limiting (60 FPS)
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    
    return 0;
}
```

## Styling

**Custom Nuklear Theme:**
```cpp
void ApplyJesterTheme(nk_context* ctx) {
    struct nk_color table[NK_COLOR_COUNT];
    table[NK_COLOR_TEXT] = nk_rgba(210, 210, 210, 255);
    table[NK_COLOR_WINDOW] = nk_rgba(30, 33, 40, 215);
    table[NK_COLOR_HEADER] = nk_rgba(40, 45, 50, 220);
    table[NK_COLOR_BORDER] = nk_rgba(65, 70, 75, 255);
    table[NK_COLOR_BUTTON] = nk_rgba(50, 60, 70, 255);
    table[NK_COLOR_BUTTON_HOVER] = nk_rgba(60, 75, 90, 255);
    table[NK_COLOR_BUTTON_ACTIVE] = nk_rgba(70, 90, 110, 255);
    table[NK_COLOR_TOGGLE] = nk_rgba(40, 45, 50, 255);
    table[NK_COLOR_TOGGLE_HOVER] = nk_rgba(50, 60, 70, 255);
    table[NK_COLOR_TOGGLE_CURSOR] = nk_rgba(80, 120, 160, 255);
    table[NK_COLOR_SELECT] = nk_rgba(40, 45, 50, 255);
    table[NK_COLOR_SELECT_ACTIVE] = nk_rgba(80, 120, 160, 255);
    table[NK_COLOR_SLIDER] = nk_rgba(40, 45, 50, 255);
    table[NK_COLOR_SLIDER_CURSOR] = nk_rgba(80, 120, 160, 245);
    table[NK_COLOR_SLIDER_CURSOR_HOVER] = nk_rgba(90, 135, 180, 255);
    table[NK_COLOR_SLIDER_CURSOR_ACTIVE] = nk_rgba(100, 150, 200, 255);
    table[NK_COLOR_PROPERTY] = nk_rgba(40, 45, 50, 255);
    table[NK_COLOR_EDIT] = nk_rgba(40, 45, 50, 225);
    table[NK_COLOR_EDIT_CURSOR] = nk_rgba(210, 210, 210, 255);
    table[NK_COLOR_COMBO] = nk_rgba(40, 45, 50, 255);
    table[NK_COLOR_CHART] = nk_rgba(40, 45, 50, 255);
    table[NK_COLOR_CHART_COLOR] = nk_rgba(80, 120, 160, 255);
    table[NK_COLOR_CHART_COLOR_HIGHLIGHT] = nk_rgba(100, 150, 200, 255);
    table[NK_COLOR_SCROLLBAR] = nk_rgba(40, 45, 50, 255);
    table[NK_COLOR_SCROLLBAR_CURSOR] = nk_rgba(65, 70, 75, 255);
    table[NK_COLOR_SCROLLBAR_CURSOR_HOVER] = nk_rgba(75, 85, 95, 255);
    table[NK_COLOR_SCROLLBAR_CURSOR_ACTIVE] = nk_rgba(85, 100, 115, 255);
    table[NK_COLOR_TAB_HEADER] = nk_rgba(40, 45, 50, 255);
    
    nk_style_from_table(ctx, table);
}
```

## Implementation Steps

### Step 1: Nuklear Setup (1 day)
- Add Nuklear to project
- Basic window creation
- Input handling

### Step 2: Main Window (2 days)
- Status panel
- Aircraft panel
- Mode panel
- Audio visualization

### Step 3: Settings Window (2 days)
- Device selection
- Voice configuration
- PTT key binding

### Step 4: Minimal Overlay (1 day)
- Corner HUD
- Activity indicators

### Step 5: Integration (1 day)
- Connect to Application
- Read system state
- Update on events

### Step 6: Polish (1 day)
- Custom theme
- Layout refinement
- Performance optimization

## Dependencies

### Required Libraries
- **Nuklear** - Immediate-mode GUI (single header)
- **GDI** (Windows) - For rendering backend

## Testing Strategy

### Manual Testing
- Visual inspection of all panels
- Test all controls (buttons, sliders, dropdowns)
- Verify state updates in real-time
- Test minimal overlay mode

### Performance Testing
- UI should not impact frame rate (<1ms per frame)
- No stuttering or lag

## Deliverables

1. ✅ Nuklear integration
2. ✅ Main window with all panels
3. ✅ Settings window
4. ✅ Minimal overlay
5. ✅ UIManager coordinator
6. ✅ Custom theme
7. ✅ Integration with Application

## Success Criteria

- All system state visible in UI
- Can change settings via UI
- Minimal overlay functional
- <1ms per frame overhead
- Clean, readable layout
- No crashes or glitches

## Next Steps

After UI is complete:
1. Add more detailed debug info
2. Create aircraft-specific panels
3. Add visualization for sequences/checklists
4. Performance graphs (optional)

---

**Estimated Time:** 7-8 days  
**Priority:** High (needed for user feedback and configuration)

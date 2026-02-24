# UI Layer (wxWidgets) - Overview

## Status

Nuklear has been removed. The UI layer is being rebuilt with **wxWidgets 3.2.x**
per `docs/race-to-finish_2-18-2026/wxWidget_Plan.md`.

## What Was Removed

| File | Reason |
|---|---|
| `nuklear.h` | Nuklear single-header library |
| `nuklear_gdi.h` | Nuklear Win32 GDI rendering backend |
| `nuklear_ui.h/cpp` | NuklearUI wrapper class |
| `disco_window.h/cpp` | Nuklear 4-tab window implementation |
| `ui_manager.h/cpp` | UIManager wrapping NuklearUI |

## What Was Kept

These files are **framework-agnostic** and carry over unchanged to wxWidgets:

| File | Purpose |
|---|---|
| `ui_event_queue.h/cpp` | Thread-safe queue for posting UI events from background threads |
| `disco_ui_state.h/cpp` | UI state struct updated by the main thread from the event queue |

## Planned wxWidgets Files (Phase 4)

```
src/ui/
├── DiscoApp.h/cpp          ← wxApp subclass (entry point)
├── MainFrame.h/cpp         ← wxFrame with wxNotebook, wxTimer drain loop
├── MonitorPanel.h/cpp      ← Tab 1: aircraft status, transcript, mic pulse
├── ChecklistPanel.h/cpp    ← Tab 2: checklist items with checkboxes
├── ConfigPanel.h/cpp       ← Tab 3: mic/voice combos, PTT, volume sliders
├── DebugPanel.h/cpp        ← Tab 4: BIOS stream, ASR confidence, intent trace
├── ui_event_queue.h/cpp    ← (kept) thread-safe event queue
└── disco_ui_state.h/cpp    ← (kept) UI state struct
```

## Architecture

```
DiscoApp (wxApp)
└── MainFrame (wxFrame, wxSTAY_ON_TOP)
    ├── wxNotebook
    │   ├── MonitorPanel   (wxPanel)
    │   ├── ChecklistPanel (wxPanel + wxScrolledWindow)
    │   ├── ConfigPanel    (wxPanel + wxFlexGridSizer)
    │   └── DebugPanel     (wxPanel, --debug flag only)
    └── wxTimer (33ms) → drains UIEventQueue on main thread
```

## Threading Model

Background threads (`VoiceManager`, `SequenceRunner`, `ChecklistManager`) push
`UIEvent` structs onto `UIEventQueue`. The `wxTimer` in `MainFrame` drains the
queue every 33 ms on the main thread. **Never call any `wxWindow` method from a
background thread.**

## Components

### System Status Structure

```cpp
struct SystemStatus {
    bool dcs_connected;     // DCS-BIOS connection
    bool asr_ready;         // ASR engine ready
    bool tts_ready;         // TTS engine ready
    bool is_listening;      // Microphone active
    bool is_speaking;       // TTS active
    
    std::string current_aircraft;  // Active aircraft
    std::string current_mode;      // Operational mode
    
    float input_level;      // Mic input 0.0-1.0
    float tts_volume;       // TTS volume 0.0-1.0
    
    int fps;                // Current FPS
    float frame_time;       // Frame time (ms)
};
```

### Main Window Panels

1. **System Status Panel**
   - DCS-BIOS connection (green/red)
   - ASR engine status (green/orange)
   - TTS engine status (green/orange)
   - Listening activity (yellow/gray)
   - Speaking activity (yellow/gray)

2. **Aircraft Panel**
   - Active aircraft name
   - Module version
   - Loaded commands

3. **Mode Panel**
   - Current operational mode
   - Mode selection buttons
   - Quick mode switching

4. **Debug Panel** (optional)
   - FPS counter
   - Frame time
   - Input level
   - Recent conversation history

### Minimal Overlay

Compact HUD for in-flight use:
- Mode indicator
- Activity status (speaking/listening/idle)
- Last recognized command

## Nuklear Integration

### Setting Up Nuklear

**Option 1: Use stub (current)**
- Compiles but displays nothing
- Good for testing build system

**Option 2: Download real Nuklear**
```bash
# Download nuklear.h
curl -o src/ui/nuklear.h https://raw.githubusercontent.com/Immediate-Mode-UI/Nuklear/master/nuklear.h

# Download nuklear_gdi.h
curl -o src/ui/nuklear_gdi.h https://raw.githubusercontent.com/Immediate-Mode-UI/Nuklear/master/demo/gdi/nuklear_gdi.h
```

### Nuklear Features Used

- Windows (NK_WINDOW_*)
- Layouts (nk_layout_row_dynamic)
- Labels (nk_label, nk_label_colored)
- Buttons (nk_button_label)
- Trees (nk_tree_push/pop)
- Custom styling

## Custom Theme

"Disco" theme - dark blue/gray:
- Background: RGB(30, 33, 40)
- Header: RGB(40, 45, 50)
- Button: RGB(50, 60, 70)
- Button Hover: RGB(60, 75, 90)
- Active/Selected: RGB(80, 120, 160)
- Text: RGB(210, 210, 210)

## UI Controls

### Toggle Windows

```cpp
ui_manager.ToggleMainWindow();   // Show/hide main window
ui_manager.ToggleOverlay();       // Show/hide minimal overlay
ui_manager.ShowSettings();        // Open settings
```

### Update Status

```cpp
SystemStatus status;
status.dcs_connected = dcs_manager.IsConnected();
status.asr_ready = asr_engine.IsReady();
status.is_listening = asr_manager.IsActive();
// ... set other fields

ui_manager.SetSystemStatus(status);
```

## Performance

- Target: 60 FPS
- UI overhead: < 1ms per frame
- Immediate mode: No retained state
- GDI rendering: Simple and efficient

## Platform Support

### Windows (Current)
- ✅ GDI backend
- ✅ Win32 window integration
- ✅ Windows messages for input

### Linux/macOS (Future)
- ⏳ X11 backend
- ⏳ GLFW backend
- ⏳ SDL2 backend

## Integration

### With Application Core

```cpp
class Application {
    void Run() {
        while (running_) {
            // Update subsystems
            dcs_manager_->Update();
            conversation_manager_->Update();
            
            // Update UI with current state
            SystemStatus status;
            status.dcs_connected = dcs_manager_->IsConnected();
            status.current_aircraft = dcs_manager_->GetCurrentAircraft();
            // ... populate status
            
            ui_manager_->SetSystemStatus(status);
            ui_manager_->Update();
            ui_manager_->Render();
        }
    }
    
private:
    std::unique_ptr<UIManager> ui_manager_;
};
```

### With DCS Manager

```cpp
// Show DCS connection status
status.dcs_connected = dcs_manager.IsConnected();
status.current_aircraft = dcs_manager.GetCurrentAircraft();
```

### With Conversation Engine

```cpp
// Show conversation history in debug panel
auto history = conversation.GetContext().GetRecentHistory(5);
// Display in UI...
```

## Files

- `src/ui/nuklear.h` - Nuklear library (stub/real)
- `src/ui/nuklear_gdi.h` - GDI backend (stub/real)
- `src/ui/nuklear_ui.h/cpp` - Nuklear wrapper
- `src/ui/ui_manager.h/cpp` - High-level UI coordinator
- `tests/ui_demo.cpp` - Interactive demo

## Demo Program

### Features
- Simulated system status updates
- Activity cycling (idle → listening → speaking)
- FPS counter
- Frame time display
- Interactive buttons
- Debug panel toggle

### Controls
- Click "Show Debug" to see debug info
- Click mode buttons to see console output
- Close window to exit

### Output Example
```
==============================================
Jester UI Layer Demo
==============================================

[NuklearUI] Initializing UI...
  Window size: 800x600
[NuklearUI] UI initialized successfully
[UIManager] UI Manager initialized successfully

=== UI Demo Running ===
Controls:
  - Click 'Show Debug' to see debug panel
  - Click mode buttons to see console output
  - Close window to exit
```

## Known Limitations

1. **Stub Mode**: Current implementation uses stubs
   - No visual output (but compiles)
   - Replace with real Nuklear for full functionality

2. **Windows Only**: GDI backend is Windows-specific
   - Port to X11/GLFW/SDL2 for cross-platform

3. **No Settings Persistence**: Settings not saved
   - Future: Save to config file

4. **No PTT Key Capture**: PTT binding not implemented
   - Future: Capture key press events

## Next Steps

### Phase 1: Get Real Nuklear
1. Download nuklear.h and nuklear_gdi.h
2. Replace stubs
3. Test visual output
4. Verify all panels render

### Phase 2: Full Integration
1. Connect to actual Application class
2. Read real system status
3. Implement mode switching callbacks
4. Add event subscriptions

### Phase 3: Settings Window
1. Audio device selection
2. Voice configuration
3. PTT key binding
4. Settings persistence

### Phase 4: Advanced Features
1. Audio level meters
2. Conversation history display
3. Performance graphs
4. Aircraft-specific panels

## Troubleshooting

### UI doesn't appear
- Check window handle is valid
- Verify Initialize() returned true
- Ensure Update() and Render() called every frame

### Text is blurry/wrong size
- Check DPI scaling settings
- Adjust font size in nk_gdifont_create()

### Poor performance
- Check frame time in debug panel
- Reduce UI complexity if > 1ms
- Consider minimal overlay mode

## See Also

- Nuklear documentation: https://github.com/Immediate-Mode-UI/Nuklear
- `UI_SUBSYSTEM_SUMMARY.md` - Full implementation details
- `docs/subsystem_02_ui.md` - Original design document

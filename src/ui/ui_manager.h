#pragma once

#include "ui/nuklear_ui.h"
#include <memory>
#include <string>

namespace jester {

// System status structure (simplified for Phase 0)
struct SystemStatus {
    bool dcs_connected = false;
    bool asr_ready = false;
    bool tts_ready = false;
    bool is_listening = false;
    bool is_speaking = false;
    
    std::string current_aircraft = "unknown";
    std::string current_mode = "direct_control";
    
    float input_level = 0.0f;
    float tts_volume = 1.0f;
    
    int fps = 60;
    float frame_time = 16.0f;
};

class UIManager {
public:
    UIManager();
    ~UIManager();
    
    // Prevent copying
    UIManager(const UIManager&) = delete;
    UIManager& operator=(const UIManager&) = delete;
    
    // Initialization
    bool Initialize(void* window_handle, int width, int height);
    void Shutdown();
    
    // Frame management
    void Update();
    void Render();
    
    // Window controls
    void ToggleMainWindow();
    void ToggleOverlay();
    void ShowSettings();
    
    // Set system status (from application)
    void SetSystemStatus(const SystemStatus& status);
    
private:
    void RenderMainWindow();
    void RenderStatusPanel(nk_context* ctx);
    void RenderAircraftPanel(nk_context* ctx);
    void RenderModePanel(nk_context* ctx);
    void RenderDebugPanel(nk_context* ctx);
    
    void RenderMinimalOverlay();
    
    std::unique_ptr<NuklearUI> nuklear_;
    
    bool show_main_window_;
    bool show_overlay_;
    bool show_debug_panel_;
    
    SystemStatus system_status_;
};

} // namespace jester

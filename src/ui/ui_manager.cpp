#include "ui/ui_manager.h"
#include <iostream>

namespace jester {

UIManager::UIManager()
    : show_main_window_(true)
    , show_overlay_(false)
    , show_debug_panel_(false) {
}

UIManager::~UIManager() {
    Shutdown();
}

bool UIManager::Initialize(void* window_handle, int width, int height) {
    std::cout << "[UIManager] Initializing UI Manager...\n";
    
    // Create Nuklear UI
    nuklear_ = std::make_unique<NuklearUI>(window_handle);
    
    if (!nuklear_->Initialize(width, height)) {
        std::cerr << "[UIManager] Failed to initialize Nuklear UI\n";
        return false;
    }
    
    std::cout << "[UIManager] UI Manager initialized successfully\n";
    return true;
}

void UIManager::Shutdown() {
    std::cout << "[UIManager] Shutting down UI Manager...\n";
    
    if (nuklear_) {
        nuklear_->Shutdown();
        nuklear_.reset();
    }
    
    std::cout << "[UIManager] UI Manager shutdown complete\n";
}

void UIManager::Update() {
    if (!nuklear_) {
        return;
    }
    
    nuklear_->BeginFrame();
    nuklear_->HandleInput();
    
    // Render active windows
    if (show_main_window_) {
        RenderMainWindow();
    }
    
    if (show_overlay_) {
        RenderMinimalOverlay();
    }
    
    nuklear_->EndFrame();
}

void UIManager::Render() {
    if (!nuklear_) {
        return;
    }
    
    nuklear_->Render();
}

void UIManager::ToggleMainWindow() {
    show_main_window_ = !show_main_window_;
    std::cout << "[UIManager] Main window " << (show_main_window_ ? "shown" : "hidden") << "\n";
}

void UIManager::ToggleOverlay() {
    show_overlay_ = !show_overlay_;
    std::cout << "[UIManager] Overlay " << (show_overlay_ ? "shown" : "hidden") << "\n";
}

void UIManager::ShowSettings() {
    std::cout << "[UIManager] Settings window requested (not yet implemented)\n";
}

void UIManager::SetSystemStatus(const SystemStatus& status) {
    system_status_ = status;
}

void UIManager::RenderMainWindow() {
    nk_context* ctx = nuklear_->GetContext();

    // Main control window
    if (nk_begin(ctx, "Jester Control", nk_rect(10, 10, 400, 500),
                 NK_WINDOW_BORDER | NK_WINDOW_MOVABLE | NK_WINDOW_SCALABLE |
                 NK_WINDOW_MINIMIZABLE | NK_WINDOW_TITLE)) {

        RenderStatusPanel(ctx);

        nk_layout_row_dynamic(ctx, 10, 1);  // Spacer

        RenderAircraftPanel(ctx);

        nk_layout_row_dynamic(ctx, 10, 1);  // Spacer

        RenderModePanel(ctx);

        if (show_debug_panel_) {
            nk_layout_row_dynamic(ctx, 10, 1);  // Spacer
            RenderDebugPanel(ctx);
        }

        // Bottom controls
        nk_layout_row_dynamic(ctx, 30, 2);
        if (nk_button_label(ctx, "Settings")) {
            ShowSettings();
        }
        if (nk_button_label(ctx, show_debug_panel_ ? "Hide Debug" : "Show Debug")) {
            show_debug_panel_ = !show_debug_panel_;
        }

        nk_end(ctx);  // MOVED INSIDE the if block
    }
}

void UIManager::RenderStatusPanel(nk_context* ctx) {
    if (nk_tree_push(ctx, NK_TREE_TAB, "System Status", NK_MAXIMIZED)) {
        nk_layout_row_dynamic(ctx, 20, 2);
        
        // DCS Connection
        nk_label(ctx, "DCS-BIOS:", NK_TEXT_LEFT);
        nk_label_colored(ctx, system_status_.dcs_connected ? "Connected" : "Disconnected",
                        NK_TEXT_LEFT,
                        system_status_.dcs_connected ? nk_rgb(0, 255, 0) : nk_rgb(255, 0, 0));
        
        // ASR Status
        nk_label(ctx, "ASR Engine:", NK_TEXT_LEFT);
        nk_label_colored(ctx, system_status_.asr_ready ? "Ready" : "Not Ready",
                        NK_TEXT_LEFT,
                        system_status_.asr_ready ? nk_rgb(0, 255, 0) : nk_rgb(255, 128, 0));
        
        // TTS Status
        nk_label(ctx, "TTS Engine:", NK_TEXT_LEFT);
        nk_label_colored(ctx, system_status_.tts_ready ? "Ready" : "Not Ready",
                        NK_TEXT_LEFT,
                        system_status_.tts_ready ? nk_rgb(0, 255, 0) : nk_rgb(255, 128, 0));
        
        // Activity indicators
        nk_label(ctx, "Listening:", NK_TEXT_LEFT);
        nk_label_colored(ctx, system_status_.is_listening ? "ACTIVE" : "Idle",
                        NK_TEXT_LEFT,
                        system_status_.is_listening ? nk_rgb(255, 255, 0) : nk_rgb(128, 128, 128));
        
        nk_label(ctx, "Speaking:", NK_TEXT_LEFT);
        nk_label_colored(ctx, system_status_.is_speaking ? "ACTIVE" : "Idle",
                        NK_TEXT_LEFT,
                        system_status_.is_speaking ? nk_rgb(255, 255, 0) : nk_rgb(128, 128, 128));
        
        nk_tree_pop(ctx);
    }
}

void UIManager::RenderAircraftPanel(nk_context* ctx) {
    if (nk_tree_push(ctx, NK_TREE_TAB, "Aircraft", NK_MAXIMIZED)) {
        nk_layout_row_dynamic(ctx, 20, 2);
        
        nk_label(ctx, "Active Aircraft:", NK_TEXT_LEFT);
        nk_label(ctx, system_status_.current_aircraft.c_str(), NK_TEXT_LEFT);
        
        nk_label(ctx, "Module Version:", NK_TEXT_LEFT);
        nk_label(ctx, "1.0.0", NK_TEXT_LEFT);
        
        nk_tree_pop(ctx);
    }
}

void UIManager::RenderModePanel(nk_context* ctx) {
    if (nk_tree_push(ctx, NK_TREE_TAB, "Operational Mode", NK_MAXIMIZED)) {
        nk_layout_row_dynamic(ctx, 20, 1);
        nk_label(ctx, ("Current: " + system_status_.current_mode).c_str(), NK_TEXT_LEFT);
        
        // Mode selection buttons
        nk_layout_row_dynamic(ctx, 30, 2);
        
        if (nk_button_label(ctx, "Direct Control")) {
            std::cout << "[UIManager] Mode change requested: direct_control\n";
        }
        if (nk_button_label(ctx, "Sequence")) {
            std::cout << "[UIManager] Mode change requested: sequence\n";
        }
        if (nk_button_label(ctx, "Checklist")) {
            std::cout << "[UIManager] Mode change requested: checklist\n";
        }
        if (nk_button_label(ctx, "Training")) {
            std::cout << "[UIManager] Mode change requested: training\n";
        }
        
        nk_tree_pop(ctx);
    }
}

void UIManager::RenderDebugPanel(nk_context* ctx) {
    if (nk_tree_push(ctx, NK_TREE_TAB, "Debug Info", NK_MINIMIZED)) {
        nk_layout_row_dynamic(ctx, 20, 2);
        
        nk_label(ctx, "FPS:", NK_TEXT_LEFT);
        char fps_str[32];
        snprintf(fps_str, sizeof(fps_str), "%d", system_status_.fps);
        nk_label(ctx, fps_str, NK_TEXT_LEFT);
        
        nk_label(ctx, "Frame Time:", NK_TEXT_LEFT);
        char ft_str[32];
        snprintf(ft_str, sizeof(ft_str), "%.1fms", system_status_.frame_time);
        nk_label(ctx, ft_str, NK_TEXT_LEFT);
        
        nk_label(ctx, "Input Level:", NK_TEXT_LEFT);
        char il_str[32];
        snprintf(il_str, sizeof(il_str), "%.0f%%", system_status_.input_level * 100.0f);
        nk_label(ctx, il_str, NK_TEXT_LEFT);
        
        nk_tree_pop(ctx);
    }
}

void UIManager::RenderMinimalOverlay() {
    nk_context* ctx = nuklear_->GetContext();

    // Small overlay in corner
    if (nk_begin(ctx, "Jester", nk_rect(10, 10, 200, 100),
                 NK_WINDOW_BORDER | NK_WINDOW_NO_SCROLLBAR)) {

        nk_layout_row_dynamic(ctx, 20, 1);

        // Mode indicator
        nk_label(ctx, ("Mode: " + system_status_.current_mode).c_str(), NK_TEXT_LEFT);

        // Activity indicator
        struct nk_color color;
        const char* status_text;

        if (system_status_.is_speaking) {
            color = nk_rgb(0, 255, 0);  // Green = speaking
            status_text = "● Speaking";
        } else if (system_status_.is_listening) {
            color = nk_rgb(255, 255, 0);  // Yellow = listening
            status_text = "● Listening";
        } else {
            color = nk_rgb(128, 128, 128);  // Gray = idle
            status_text = "○ Idle";
        }

        nk_label_colored(ctx, status_text, NK_TEXT_LEFT, color);

        nk_end(ctx);  // MOVED INSIDE the if block
    }
}

} // namespace jester

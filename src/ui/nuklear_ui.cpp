// Define Nuklear implementations ONCE here
#define NK_IMPLEMENTATION
#define NK_GDI_IMPLEMENTATION

#include "ui/nuklear_ui.h"
#include <iostream>

namespace jester {

NuklearUI::NuklearUI(void* window_handle)
    : initialized_(false)
    , ctx_(nullptr)
#ifdef _WIN32
    , window_(static_cast<HWND>(window_handle))
    , window_dc_(nullptr)
    , font_(nullptr)
#endif
{
}

NuklearUI::~NuklearUI() {
    Shutdown();
}

bool NuklearUI::Initialize(int width, int height) {
    if (initialized_) {
        return true;
    }
    
    std::cout << "[NuklearUI] Initializing UI...\n";
    std::cout << "  Window size: " << width << "x" << height << "\n";
    
#ifdef _WIN32
    // Get device context
    window_dc_ = GetDC(window_);
    if (!window_dc_) {
        std::cerr << "[NuklearUI] Failed to get device context\n";
        return false;
    }
    
    // Create font
    font_ = nk_gdifont_create("Arial", 14);
    if (!font_) {
        std::cerr << "[NuklearUI] Failed to create font\n";
        ReleaseDC(window_, window_dc_);
        return false;
    }

    // Initialize Nuklear with GDI backend
    // nk_gdi_init returns a pointer to the context (not the context itself)
    ctx_ = nk_gdi_init(font_, window_dc_, width, height);
    if (!ctx_) {
        std::cerr << "[NuklearUI] Failed to initialize Nuklear GDI\n";
        ReleaseDC(window_, window_dc_);
        return false;
    }

    // Apply default theme
    ApplyDefaultTheme();

    initialized_ = true;
    std::cout << "[NuklearUI] UI initialized successfully\n";
    return true;
#else
    std::cerr << "[NuklearUI] Only Windows/GDI backend is currently supported\n";
    return false;
#endif
}

void NuklearUI::Shutdown() {
    if (!initialized_) {
        return;
    }
    
    std::cout << "[NuklearUI] Shutting down UI...\n";
    
#ifdef _WIN32
    nk_gdi_shutdown();
    
    if (window_dc_) {
        ReleaseDC(window_, window_dc_);
        window_dc_ = nullptr;
    }
#endif
    
    initialized_ = false;
    std::cout << "[NuklearUI] UI shutdown complete\n";
}

void NuklearUI::BeginFrame() {
    if (!initialized_ || !ctx_) {
        return;
    }

    nk_input_begin(ctx_);
}

void NuklearUI::EndFrame() {
    if (!initialized_ || !ctx_) {
        return;
    }

    nk_input_end(ctx_);
}

void NuklearUI::HandleInput() {
#ifdef _WIN32
    if (!initialized_) {
        return;
    }
    
    // Process Windows messages for input
    MSG msg;
    while (PeekMessage(&msg, window_, 0, 0, PM_REMOVE)) {
        // Handle specific messages for Nuklear
        if (msg.message == WM_KEYDOWN || msg.message == WM_KEYUP ||
            msg.message == WM_LBUTTONDOWN || msg.message == WM_LBUTTONUP ||
            msg.message == WM_RBUTTONDOWN || msg.message == WM_RBUTTONUP ||
            msg.message == WM_MOUSEMOVE) {
            // nk_gdi_handle_event takes (hwnd, msg, wparam, lparam)
            nk_gdi_handle_event(msg.hwnd, msg.message, msg.wParam, msg.lParam);
        }

        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
#endif
}

void NuklearUI::Render() {
    if (!initialized_) {
        return;
    }
    
#ifdef _WIN32
    // Clear and render
    nk_gdi_render(nk_rgb(30, 30, 30));
#endif
}

void NuklearUI::SetWindowSize(int width, int height) {
    std::cout << "[NuklearUI] Window size changed: " << width << "x" << height << "\n";
    // GDI backend handles this automatically
}

void NuklearUI::ApplyDefaultTheme() {
    // Custom "Jester" theme - dark blue/gray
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

    nk_style_from_table(ctx_, table);

    std::cout << "[NuklearUI] Applied Jester theme\n";
}

} // namespace jester

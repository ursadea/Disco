#pragma once

#define NK_INCLUDE_FIXED_TYPES
#define NK_INCLUDE_STANDARD_IO
#define NK_INCLUDE_STANDARD_VARARGS
#define NK_INCLUDE_DEFAULT_ALLOCATOR
#define NK_INCLUDE_VERTEX_BUFFER_OUTPUT
#define NK_INCLUDE_FONT_BAKING
#define NK_INCLUDE_DEFAULT_FONT

// Platform detection
#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN
    #include <windows.h>
    // DO NOT define NK_GDI_IMPLEMENTATION here - it should be in ONE .cpp file only
#endif

#include "nuklear.h"

#ifdef _WIN32
    #include "nuklear_gdi.h"
#endif

#include <memory>

namespace jester {

class NuklearUI {
public:
    NuklearUI(void* window_handle);
    ~NuklearUI();
    
    // Prevent copying
    NuklearUI(const NuklearUI&) = delete;
    NuklearUI& operator=(const NuklearUI&) = delete;
    
    // Initialization
    bool Initialize(int width, int height);
    void Shutdown();
    
    // Frame management
    void BeginFrame();
    void EndFrame();
    void Render();
    
    // Input handling
    void HandleInput();
    
    // Access
    nk_context* GetContext() { return ctx_; }
    const nk_context* GetContext() const { return ctx_; }

    // Window management
    void SetWindowSize(int width, int height);

private:
    void ApplyDefaultTheme();

#ifdef _WIN32
    HWND window_;
    HDC window_dc_;
    GdiFont* font_;
#endif

    nk_context* ctx_;  // Store pointer, not the object itself
    bool initialized_;
};

} // namespace jester

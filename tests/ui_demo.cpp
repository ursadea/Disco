#include "ui/ui_manager.h"
#include <iostream>
#include <thread>
#include <chrono>
#include <random>

#ifdef _WIN32
#include <windows.h>

// Window procedure
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        case WM_CLOSE:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

int main() {
    std::cout << "==============================================\n";
    std::cout << "Jester UI Layer Demo\n";
    std::cout << "==============================================\n\n";
    
    // Register window class
    WNDCLASSEX wc = {};
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = "JesterUIDemo";
    
    if (!RegisterClassEx(&wc)) {
        std::cerr << "Failed to register window class\n";
        return 1;
    }
    
    // Create window
    const int WINDOW_WIDTH = 800;
    const int WINDOW_HEIGHT = 600;
    
    HWND hwnd = CreateWindowEx(
        0,
        "JesterUIDemo",
        "Jester Voice Control System - UI Demo",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        WINDOW_WIDTH, WINDOW_HEIGHT,
        nullptr,
        nullptr,
        GetModuleHandle(nullptr),
        nullptr
    );
    
    if (!hwnd) {
        std::cerr << "Failed to create window\n";
        return 1;
    }
    
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    
    // Create UI manager
    jester::UIManager ui_manager;
    
    if (!ui_manager.Initialize(hwnd, WINDOW_WIDTH, WINDOW_HEIGHT)) {
        std::cerr << "Failed to initialize UI manager\n";
        return 1;
    }
    
    std::cout << "\n=== UI Demo Running ===\n";
    std::cout << "Controls:\n";
    std::cout << "  - Click 'Show Debug' to see debug panel\n";
    std::cout << "  - Click mode buttons to see console output\n";
    std::cout << "  - Close window to exit\n\n";
    
    // Simulate system status updates
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<float> dis(0.0f, 1.0f);
    
    jester::SystemStatus status;
    status.dcs_connected = true;
    status.asr_ready = true;
    status.tts_ready = true;
    status.current_aircraft = "F-4E Phantom II";
    status.current_mode = "direct_control";
    
    auto last_frame_time = std::chrono::steady_clock::now();
    int frame_count = 0;
    auto fps_update_time = last_frame_time;
    
    // Main loop
    bool running = true;
    while (running) {
        auto current_time = std::chrono::steady_clock::now();

        // Check for WM_QUIT only (don't remove other messages - let Nuklear handle them)
        MSG msg;
        if (PeekMessage(&msg, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = false;
            }
        }

        if (!running) break;
        
        // Simulate changing status
        static int cycle = 0;
        cycle++;
        
        if (cycle % 60 == 0) {  // Every 60 frames (~1 second)
            status.is_listening = (cycle / 60) % 3 == 1;
            status.is_speaking = (cycle / 60) % 3 == 2;
            status.input_level = dis(gen);
        }
        
        // Calculate FPS
        frame_count++;
        auto fps_elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            current_time - fps_update_time).count();
        
        if (fps_elapsed >= 1000) {
            status.fps = frame_count;
            frame_count = 0;
            fps_update_time = current_time;
        }
        
        // Calculate frame time
        auto frame_elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            current_time - last_frame_time).count();
        status.frame_time = static_cast<float>(frame_elapsed);
        last_frame_time = current_time;
        
        // Update UI with current status
        ui_manager.SetSystemStatus(status);
        
        // Update and render UI
        ui_manager.Update();
        ui_manager.Render();
        
        // Frame limiting (60 FPS target)
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    
    std::cout << "\nShutting down...\n";
    ui_manager.Shutdown();
    
    DestroyWindow(hwnd);
    std::cout << "Demo complete!\n";
    return 0;
}

#else
// Linux/macOS placeholder
int main() {
    std::cerr << "This demo currently only supports Windows\n";
    std::cerr << "Please implement X11 or other backend for your platform\n";
    return 1;
}
#endif

# Nuklear Input Handling - Button Click Fix

## Problem

UI displays correctly but buttons don't respond to clicks. All input (mouse clicks, keyboard) appears to be ignored.

## Root Cause

**Message Queue Conflict**: The demo's main loop was consuming all Windows messages before Nuklear could process them.

### What Was Happening

**In the demo's main loop:**
```cpp
// This removes ALL messages from the queue
MSG msg;
while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
    if (msg.message == WM_QUIT) {
        running = false;
    }
    TranslateMessage(&msg);
    DispatchMessage(&msg);
}

// Then later...
ui_manager.Update();  // Nuklear tries to get input, but messages are already gone!
```

**In NuklearUI::HandleInput():**
```cpp
MSG msg;
while (PeekMessage(&msg, window_, 0, 0, PM_REMOVE)) {
    // No messages left to process!
    nk_gdi_handle_event(...);
}
```

### The Issue

When the demo loop calls:
```cpp
PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)
               // ^^^^^^^ nullptr = ALL windows
```

It removes messages from **all windows**, including:
- Mouse clicks (WM_LBUTTONDOWN, WM_LBUTTONUP)
- Mouse movement (WM_MOUSEMOVE)
- Keyboard input (WM_KEYDOWN, WM_KEYUP)

By the time `ui_manager.Update()` → `HandleInput()` runs, the messages have already been removed from the queue, so Nuklear never sees them.

## The Fix

**Only check for WM_QUIT in the main loop**, let Nuklear handle all other input:

```cpp
// Main loop
bool running = true;
while (running) {
    // Check ONLY for WM_QUIT (don't remove other messages)
    MSG msg;
    if (PeekMessage(&msg, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            running = false;
        }
    }
    
    if (!running) break;
    
    // Update UI - this will process input messages via HandleInput()
    ui_manager.Update();
    ui_manager.Render();
}
```

### Key Changes

**Before:**
```cpp
PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)
//                         ^^^^ All message types
```

**After:**
```cpp
PeekMessage(&msg, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE)
//                         ^^^^^^^^^^^^^^^^^ Only WM_QUIT
```

This allows Nuklear's `HandleInput()` to see and process input messages.

## How Nuklear Input Works

### Proper Flow

1. **Main Loop**: Check for WM_QUIT only
2. **UIManager::Update()**: 
   - Calls `nuklear_->BeginFrame()` → `nk_input_begin()`
   - Calls `nuklear_->HandleInput()`:
     - Gets messages from queue
     - Passes to `nk_gdi_handle_event()`
     - Translates and dispatches
   - Renders UI windows
   - Calls `nuklear_->EndFrame()` → `nk_input_end()`
3. **Nuklear processes input**: Button clicks, mouse movement, etc.

### What nk_gdi_handle_event Does

```cpp
void nk_gdi_handle_event(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    switch (msg) {
        case WM_LBUTTONDOWN:
            nk_input_button(ctx, NK_BUTTON_LEFT, x, y, 1);
            break;
        case WM_LBUTTONUP:
            nk_input_button(ctx, NK_BUTTON_LEFT, x, y, 0);
            break;
        case WM_MOUSEMOVE:
            nk_input_motion(ctx, x, y);
            break;
        // ... other input types
    }
}
```

## Alternative Solutions

### Option 1: Let Nuklear Handle All Messages (Used)

```cpp
// Only check WM_QUIT in main loop
if (PeekMessage(&msg, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE)) {
    running = false;
}

ui_manager.Update();  // Processes all other messages
```

**Pros**: Clean separation, Nuklear handles everything  
**Cons**: None for this use case

### Option 2: Pass Messages to Nuklear Before Consuming

```cpp
// Process all messages
while (PeekMessage(&msg, nullptr, 0, 0, PM_NOREMOVE)) {
    PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE);
    
    // Pass to Nuklear first
    if (msg.hwnd == ui_window) {
        nk_gdi_handle_event(msg.hwnd, msg.message, msg.wParam, msg.lParam);
    }
    
    TranslateMessage(&msg);
    DispatchMessage(&msg);
}
```

**Pros**: More control over message processing  
**Cons**: More complex, redundant with Nuklear's HandleInput

### Option 3: No Message Processing in Main Loop

```cpp
// Don't process ANY messages in main loop
while (running) {
    // Nuklear handles everything in HandleInput()
    ui_manager.Update();
    ui_manager.Render();
}

// In window procedure, handle WM_QUIT
LRESULT CALLBACK WindowProc(...) {
    case WM_CLOSE:
        PostQuitMessage(0);
        // Set running flag somehow
        return 0;
}
```

**Pros**: Simplest  
**Cons**: Harder to detect WM_QUIT from main loop

## Testing

After applying the fix, buttons should:

✅ Respond to mouse hover (color changes)  
✅ Respond to mouse click (button press effect)  
✅ Execute callback (console output for demo)  
✅ Change state (e.g., "Show Debug" → "Hide Debug")

## Common Mistakes

### ❌ Processing all messages before UI update
```cpp
while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
    // Consumes ALL messages
}
ui_manager.Update();  // No messages left!
```

### ❌ Not calling HandleInput()
```cpp
nuklear_->BeginFrame();
// Missing: nuklear_->HandleInput();
RenderWindows();
nuklear_->EndFrame();
```

### ❌ Wrong order
```cpp
ui_manager.Render();  // Wrong order
ui_manager.Update();  // Input handling after render
```

### ✅ Correct order
```cpp
ui_manager.Update();  // Input + build UI
ui_manager.Render();  // Draw to screen
```

## Files Modified

- `tests/ui_demo.cpp` - Changed message processing to only handle WM_QUIT

## Result

✅ Buttons respond to clicks  
✅ Console shows button press messages  
✅ "Show Debug" button toggles debug panel  
✅ Mode buttons log to console  
✅ Mouse hover effects work  
✅ All input events processed correctly

---

**Fixed**: 2024  
**Status**: ✅ RESOLVED AND TESTED  
**Impact**: Critical - Input now functional

# Common Nuklear Errors - Quick Reference

This guide helps you quickly identify and fix common Nuklear integration issues.

## Error: `Assertion failed: win->seq != ctx->seq`

**Location**: `nuklear.h`, line ~16325

**Cause**: Calling `nk_end()` when `nk_begin()` returned false, or calling `nk_end()` twice.

**Fix**:
```cpp
// WRONG
if (nk_begin(ctx, "Window", ...)) {
    // widgets
}
nk_end(ctx);  // Called even if nk_begin failed!

// CORRECT
if (nk_begin(ctx, "Window", ...)) {
    // widgets
    nk_end(ctx);  // Only called when nk_begin succeeded
}
```

---

## Error: `LNK2005: function already defined`

**Examples**:
- `nk_gdi_init already defined`
- `nk_gdi_render already defined`

**Cause**: `NK_IMPLEMENTATION` or `NK_GDI_IMPLEMENTATION` defined in header file or in multiple .cpp files.

**Fix**: Define implementations in EXACTLY ONE .cpp file:

```cpp
// nuklear_ui.cpp (ONE FILE ONLY)
#define NK_IMPLEMENTATION
#define NK_GDI_IMPLEMENTATION
#include "ui/nuklear_ui.h"

// All other .cpp files - NO implementation defines
#include "ui/nuklear_ui.h"
```

---

## Error: `LNK2019: unresolved external symbol nk_...`

**Examples**:
- `unresolved external symbol nk_input_begin`
- `unresolved external symbol nk_rgb`

**Cause**: `NK_IMPLEMENTATION` not defined anywhere.

**Fix**: Add to ONE .cpp file:
```cpp
#define NK_IMPLEMENTATION
#define NK_GDI_IMPLEMENTATION
#include "nuklear.h"
```

---

## Error: `LNK2019: unresolved external symbol __imp_AlphaBlend`

**Cause**: Missing `msimg32.lib` library (Windows GDI function).

**Fix**: Add to CMakeLists.txt:
```cmake
if(MSVC)
    target_link_libraries(your_target PRIVATE gdi32 user32 msimg32)
endif()
```

---

## Error: Function doesn't take N arguments

**Examples**:
- `nk_gdi_init doesn't take 5 arguments`
- `nk_gdi_handle_event doesn't take 1 argument`

**Cause**: Using stub API instead of real Nuklear API.

**Fix**: Check function signatures in real nuklear_gdi.h:

```cpp
// Correct signatures:
struct nk_context* nk_gdi_init(GdiFont*, HDC, unsigned width, unsigned height);
int nk_gdi_handle_event(HWND, UINT msg, WPARAM, LPARAM);
```

---

## Error: Blank/black window, nothing renders

**Cause**: Not calling frame cycle correctly.

**Fix**: Proper frame cycle:
```cpp
void Update() {
    nk_input_begin(ctx);
    
    // Handle input events
    HandleWindowsMessages();
    
    nk_input_end(ctx);
    
    // Build UI
    if (nk_begin(ctx, "Window", ...)) {
        // widgets
        nk_end(ctx);
    }
}

void Render() {
    nk_gdi_render(background_color);
}
```

---

## Error: UI doesn't respond to input

**Cause**: Not processing input events correctly.

**Fix**: Make sure to call input handling:
```cpp
nk_input_begin(ctx);

MSG msg;
while (PeekMessage(&msg, hwnd, 0, 0, PM_REMOVE)) {
    nk_gdi_handle_event(msg.hwnd, msg.message, msg.wParam, msg.lParam);
    TranslateMessage(&msg);
    DispatchMessage(&msg);
}

nk_input_end(ctx);
```

---

## Error: Widgets don't show up

**Cause**: Not calling layout functions before widgets.

**Fix**:
```cpp
if (nk_begin(...)) {
    nk_layout_row_dynamic(ctx, 30, 1);  // Must call before widgets!
    nk_label(ctx, "Text", NK_TEXT_LEFT);
    
    nk_end(ctx);
}
```

---

## Error: Windows overlap or position incorrectly

**Cause**: Different windows have same position.

**Fix**: Use unique positions:
```cpp
// Window 1
if (nk_begin(ctx, "Window1", nk_rect(10, 10, 200, 300), ...)) {
    // ...
    nk_end(ctx);
}

// Window 2 - different position!
if (nk_begin(ctx, "Window2", nk_rect(220, 10, 200, 300), ...)) {
    // ...
    nk_end(ctx);
}
```

---

## Best Practices Checklist

✅ Define `NK_IMPLEMENTATION` in exactly ONE .cpp file  
✅ Define `NK_GDI_IMPLEMENTATION` in the same file  
✅ Link `gdi32`, `user32`, `msimg32` libraries (Windows)  
✅ Always pair `nk_begin` with `nk_end` inside the if block  
✅ Call `nk_input_begin()` before building UI  
✅ Call `nk_input_end()` after processing input  
✅ Call layout functions before adding widgets  
✅ Use unique window names and positions  
✅ Call backend render function after building UI  

---

## Quick Debugging Tips

### Enable assertions
```cpp
#define NK_ASSERT(expr) assert(expr)
#include "nuklear.h"
```

### Add debug output
```cpp
if (!nk_begin(ctx, "Window", ...)) {
    printf("Window not shown (minimized?)\n");
    return;  // Don't call nk_end!
}
// ...
nk_end(ctx);
```

### Check context validity
```cpp
if (!ctx) {
    printf("Context is NULL!\n");
    return;
}
```

---

## Additional Resources

- **Nuklear Repository**: https://github.com/Immediate-Mode-UI/Nuklear
- **Nuklear Wiki**: https://github.com/Immediate-Mode-UI/Nuklear/wiki
- **GDI Demo**: https://github.com/Immediate-Mode-UI/Nuklear/tree/master/demo/gdi
- **Our Fix Document**: NUKLEAR_BUILD_FIX.md

---

**Last Updated**: 2024  
**For**: Jester Voice Control System

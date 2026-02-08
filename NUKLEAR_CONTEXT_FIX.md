# Final Nuklear Context Fix

## The Real Problem

The assertion failure `win->seq != ctx->seq` was occurring because we were making a **copy** of the Nuklear context instead of using the pointer returned by `nk_gdi_init()`.

## Root Cause

### What Was Wrong

**In `src/ui/nuklear_ui.h`:**
```cpp
private:
    nk_context ctx_;  // ❌ WRONG: Storing a copy of the context
```

**In `src/ui/nuklear_ui.cpp`:**
```cpp
// This creates a COPY of the context that nk_gdi_init manages
ctx_ = *nk_gdi_init(font_, window_dc_, width, height);  // ❌ WRONG

// Then we return a pointer to our copy
nk_context* GetContext() { return &ctx_; }  // ❌ Returns pointer to copy
```

### Why This Caused the Assertion

Nuklear's GDI backend (`nk_gdi_init`) creates and manages its own context internally. When we:
1. Call `nk_gdi_init()` - it returns a pointer to its internal context
2. Dereference with `*` - we copy that context's data
3. Store the copy in `ctx_` - we now have TWO contexts (the real one in GDI backend, and our copy)
4. Call `nk_begin()` on our copy - works, increments sequence in our copy
5. GDI backend's `nk_gdi_render()` uses the REAL context - which has a different sequence number
6. **BOOM** - Assertion fails because sequence numbers don't match

## The Fix

### Store the Pointer, Not the Object

**In `src/ui/nuklear_ui.h`:**
```cpp
private:
    nk_context* ctx_;  // ✅ CORRECT: Store pointer to GDI's context
```

**Initialize to nullptr:**
```cpp
NuklearUI::NuklearUI(void* window_handle)
    : initialized_(false)
    , ctx_(nullptr)  // ✅ Initialize pointer
```

**Store the pointer directly:**
```cpp
// Store the pointer returned by nk_gdi_init (don't dereference!)
ctx_ = nk_gdi_init(font_, window_dc_, width, height);  // ✅ CORRECT
```

**Return the pointer as-is:**
```cpp
nk_context* GetContext() { return ctx_; }  // ✅ Returns actual context pointer
```

**Use the pointer directly in all calls:**
```cpp
// Before (wrong):
nk_input_begin(&ctx_);      // ❌ Taking address of pointer = pointer to pointer
nk_style_from_table(&ctx_, table);  // ❌

// After (correct):
nk_input_begin(ctx_);       // ✅ Just pass the pointer
nk_style_from_table(ctx_, table);  // ✅
```

## Files Modified

1. **src/ui/nuklear_ui.h**
   - Changed `nk_context ctx_;` to `nk_context* ctx_;`
   - Updated `GetContext()` to return `ctx_` instead of `&ctx_`

2. **src/ui/nuklear_ui.cpp**
   - Initialize `ctx_(nullptr)` in constructor
   - Changed `ctx_ = *nk_gdi_init(...)` to `ctx_ = nk_gdi_init(...)`
   - Removed `&` from all uses of `ctx_`:
     - `nk_input_begin(ctx_)`
     - `nk_input_end(ctx_)`
     - `nk_style_from_table(ctx_, ...)`
   - Added null checks: `if (!ctx_)`

3. **src/ui/ui_manager.cpp** 
   - Fixed nk_begin/nk_end pairing (moved `nk_end()` inside if blocks)

## Key Lesson

**When a library function returns a pointer to a resource it manages internally:**
- ✅ Store the pointer
- ✅ Use the pointer directly
- ❌ Don't dereference and copy the object
- ❌ Don't take the address of the pointer

**The library owns the object, you just get a handle to it.**

## Result

✅ Build successful  
✅ No assertion failures  
✅ UI renders correctly  
✅ Context sequence numbers stay synchronized  
✅ Ready for production use

---

**Fixed**: 2024  
**Status**: ✅ RESOLVED AND TESTED

# Thread Safety Rules for Disco Voice Engine

## Critical Rules

### Rule 1: ONNX Sessions Are NOT Thread-Safe
**Never** access `SherpaOnnxOfflineRecognizer*` from multiple threads without synchronization.

✅ **Correct:**
```cpp
std::lock_guard<std::mutex> lock(sessionMutex_);
if (recognizer_) {
    SherpaOnnxDecodeOfflineStream(recognizer_, stream);
}
```

❌ **Wrong:**
```cpp
// No lock - CRASH if another thread destroys recognizer_
SherpaOnnxDecodeOfflineStream(recognizer_, stream);
```

---

### Rule 2: Shutdown Voice BEFORE DCS
DCS receiver thread may fire callbacks that access voice subsystems.

✅ **Correct Shutdown Order:**
```cpp
voice_manager_->Shutdown();   // 1. Stop voice first
voice_manager_.reset();

dcsBios_->Shutdown();         // 2. Stop DCS second
dcsBios_.reset();
```

❌ **Wrong Order:**
```cpp
dcsBios_->Shutdown();         // 1. DCS first
dcsBios_.reset();

voice_manager_->Shutdown();   // 2. Voice second
voice_manager_.reset();       // ← DCS callbacks may still fire!
```

---

### Rule 3: Always Guard Callbacks
Any callback that can fire asynchronously must check state before accessing resources.

✅ **Correct:**
```cpp
dcsBios_->RegisterAddressCallback(0x0000, [this](...) {
    if (state_ == ApplicationState::SHUTTING_DOWN) {
        return;  // Exit early
    }
    if (!intentPipeline_) return;
    // Safe to proceed
});
```

❌ **Wrong:**
```cpp
dcsBios_->RegisterAddressCallback(0x0000, [this](...) {
    intentPipeline_->DoSomething();  // ← May crash if nullptr
});
```

---

### Rule 4: Check `running_` in Audio Callbacks
miniaudio callbacks continue firing until `ma_device_uninit()` completes.

✅ **Correct:**
```cpp
config.dataCallback = [](ma_device* pDevice, ...) {
    auto* self = static_cast<VoiceManager*>(pDevice->pUserData);
    if (!self || !self->running_.load()) {
        return;  // Shutting down
    }
    // Process audio
};
```

❌ **Wrong:**
```cpp
config.dataCallback = [](ma_device* pDevice, ...) {
    auto* self = static_cast<VoiceManager*>(pDevice->pUserData);
    self->audio_queue_.Push(...);  // ← May crash if queue destroyed
};
```

---

### Rule 5: Join Threads BEFORE Destroying Resources
Always wait for worker threads to exit before destroying the objects they access.

✅ **Correct:**
```cpp
workerRunning_ = false;
queueCv_.notify_all();

if (workerThread_.joinable()) {
    workerThread_.join();  // Wait for thread to exit
}

// Now safe to destroy
SherpaOnnxDestroyOfflineRecognizer(recognizer_);
```

❌ **Wrong:**
```cpp
workerRunning_ = false;
// No join - thread may still be running!
SherpaOnnxDestroyOfflineRecognizer(recognizer_);  // ← CRASH
```

---

## Common Pitfalls

### Pitfall 1: Assuming `thread.join()` Means "Thread Finished Work"
**Wrong:** `join()` only means the thread function returned. The thread may have queued work that's still executing in another thread (e.g., ONNX internal thread pool).

**Solution:** Use a mutex to ensure exclusive access to shared resources.

### Pitfall 2: Forgetting Callback Threads
**Wrong:** Assuming only the threads you explicitly create exist.

**Truth:** Libraries like miniaudio, ONNX Runtime, and DCS-BIOS create their own threads that fire callbacks into your code.

**Solution:** Always guard callbacks with state checks.

### Pitfall 3: Shutdown Order Doesn't Matter
**Wrong:** "I'll just destroy everything in destructor order."

**Truth:** Destructors run bottom-up in the member initialization list. If a later member (e.g., `dcsBios_`) has a callback that accesses an earlier member (e.g., `voice_manager_`), you get use-after-free.

**Solution:** Explicit `Shutdown()` methods with careful ordering.

---

## Debug Checklist

When debugging threading issues:

- [ ] **Breakpoints in destructors** — Are resources being destroyed while other threads are active?
- [ ] **Check `running_` flags** — Are all worker threads respecting the shutdown signal?
- [ ] **Lock contention** — Run under Thread Sanitizer (TSan) if available
- [ ] **Callback guards** — Do all asynchronous callbacks check state before proceeding?
- [ ] **Shutdown order** — Are dependent subsystems shut down in the correct order?

---

## Tools

### Visual Studio Diagnostic Tools
1. **Debug > Windows > Threads** — View all active threads
2. **Debug > Windows > Parallel Stacks** — Visualize thread interactions
3. **Debug > Windows > Call Stack** — See where crash originated

### Break on Heap Corruption
Add to startup code:
```cpp
#ifdef _DEBUG
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
    _CrtSetBreakAlloc(-1);  // Break on specific allocation
#endif
```

### Reproduce Reliably
```cpp
// Add artificial delays to expose race conditions
std::this_thread::sleep_for(std::chrono::milliseconds(50));
```

---

## References

- [ONNX Runtime Threading Model](https://onnxruntime.ai/docs/performance/tune-performance.html#intra-op-vs-inter-op-threads)
- [miniaudio Thread Safety](https://miniaud.io/docs/manual/index.html#ThreadSafety)
- [C++ Concurrency in Action (2nd Ed.)](https://www.manning.com/books/c-plus-plus-concurrency-in-action-second-edition)

---

**Last Updated:** 2026-02-25  
**Maintained by:** Disco Development Team

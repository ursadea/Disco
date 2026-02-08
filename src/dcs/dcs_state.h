#pragma once

#include <cstdint>
#include <unordered_map>
#include <map>
#include <functional>
#include <mutex>
#include <shared_mutex>
#include <vector>

namespace jester {

class DCSState {
public:
    DCSState() = default;
    ~DCSState() = default;
    
    // Prevent copying
    DCSState(const DCSState&) = delete;
    DCSState& operator=(const DCSState&) = delete;
    
    // Update state from DCS-BIOS export data
    void UpdateFromExport(uint16_t address, uint16_t value);
    
    // Query current state
    uint16_t GetValue(uint16_t address) const;
    bool GetValue(uint16_t address, uint16_t& value) const;
    
    // Check if address exists in state
    bool HasAddress(uint16_t address) const;
    
    // Register for state change notifications
    using StateChangeCallback = std::function<void(uint16_t address, uint16_t old_value, uint16_t new_value)>;
    using CallbackId = size_t;
    
    CallbackId Subscribe(uint16_t address, StateChangeCallback callback);
    CallbackId SubscribeRange(uint16_t start_addr, uint16_t end_addr, StateChangeCallback callback);
    void Unsubscribe(CallbackId id);
    
    // Bulk state access (for UI display)
    std::map<uint16_t, uint16_t> GetAllValues() const;
    
    // Clear all state
    void Clear();
    
    // Statistics
    size_t GetAddressCount() const;
    size_t GetCallbackCount() const;
    
    // Debug
    void DumpState() const;
    
private:
    struct CallbackInfo {
        CallbackId id;
        uint16_t start_addr;
        uint16_t end_addr;
        StateChangeCallback callback;
    };
    
    mutable std::shared_mutex state_mutex_;
    std::unordered_map<uint16_t, uint16_t> state_;
    
    mutable std::mutex callback_mutex_;
    std::vector<CallbackInfo> callbacks_;
    CallbackId next_callback_id_ = 1;
};

} // namespace jester

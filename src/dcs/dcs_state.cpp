#include "dcs/dcs_state.h"
#include <algorithm>
#include <iostream>
#include <iomanip>

namespace disco {

void DCSState::UpdateFromExport(uint16_t address, uint16_t value) {
    uint16_t old_value = 0;
    bool changed = false;
    
    {
        std::unique_lock lock(state_mutex_);
        auto it = state_.find(address);
        if (it != state_.end()) {
            old_value = it->second;
            changed = (old_value != value);
            it->second = value;
        } else {
            state_[address] = value;
            changed = true;
            old_value = 0;
        }
    }
    
    // Notify subscribers if value changed
    if (changed) {
        std::lock_guard<std::mutex> cb_lock(callback_mutex_);
        
        for (const auto& cb_info : callbacks_) {
            // Check if address is in range
            if (address >= cb_info.start_addr && address <= cb_info.end_addr) {
                try {
                    cb_info.callback(address, old_value, value);
                }
                catch (...) {
                    // Catch exceptions to prevent one callback from breaking others
                }
            }
        }
    }
}

uint16_t DCSState::GetValue(uint16_t address) const {
    std::shared_lock lock(state_mutex_);
    auto it = state_.find(address);
    return (it != state_.end()) ? it->second : 0;
}

bool DCSState::GetValue(uint16_t address, uint16_t& value) const {
    std::shared_lock lock(state_mutex_);
    auto it = state_.find(address);
    if (it != state_.end()) {
        value = it->second;
        return true;
    }
    return false;
}

bool DCSState::HasAddress(uint16_t address) const {
    std::shared_lock lock(state_mutex_);
    return state_.find(address) != state_.end();
}

DCSState::CallbackId DCSState::Subscribe(uint16_t address, StateChangeCallback callback) {
    return SubscribeRange(address, address, callback);
}

DCSState::CallbackId DCSState::SubscribeRange(uint16_t start_addr, uint16_t end_addr, 
                                               StateChangeCallback callback) {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    
    CallbackId id = next_callback_id_++;
    callbacks_.push_back({id, start_addr, end_addr, callback});
    
    return id;
}

void DCSState::Unsubscribe(CallbackId id) {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    
    callbacks_.erase(
        std::remove_if(callbacks_.begin(), callbacks_.end(),
            [id](const CallbackInfo& info) { return info.id == id; }),
        callbacks_.end()
    );
}

std::map<uint16_t, uint16_t> DCSState::GetAllValues() const {
    std::shared_lock lock(state_mutex_);
    return std::map<uint16_t, uint16_t>(state_.begin(), state_.end());
}

void DCSState::Clear() {
    std::unique_lock lock(state_mutex_);
    state_.clear();
}

size_t DCSState::GetAddressCount() const {
    std::shared_lock lock(state_mutex_);
    return state_.size();
}

size_t DCSState::GetCallbackCount() const {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    return callbacks_.size();
}

void DCSState::DumpState() const {
    std::shared_lock lock(state_mutex_);
    
    std::cout << "\n=== DCS State Dump ===\n";
    std::cout << "Total addresses: " << state_.size() << "\n";
    
    if (state_.empty()) {
        std::cout << "(No state data)\n";
    } else {
        for (const auto& [address, value] : state_) {
            std::cout << "  0x" << std::hex << std::setw(4) << std::setfill('0') << address
                      << " = 0x" << std::setw(4) << value
                      << " (" << std::dec << value << ")\n";
        }
    }
    
    std::cout << "======================\n\n";
}

} // namespace disco

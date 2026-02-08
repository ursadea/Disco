#include "core/event_bus.h"
#include <algorithm>

namespace jester {

EventBus::HandlerId EventBus::Subscribe(EventType type, EventHandler handler) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    HandlerId id = next_handler_id_++;
    handlers_[type].push_back({id, std::move(handler)});
    
    return id;
}

void EventBus::Unsubscribe(EventType type, HandlerId handler_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = handlers_.find(type);
    if (it != handlers_.end()) {
        auto& vec = it->second;
        vec.erase(
            std::remove_if(vec.begin(), vec.end(),
                [handler_id](const HandlerInfo& info) { return info.id == handler_id; }),
            vec.end()
        );
    }
}

void EventBus::Publish(const Event& event) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = handlers_.find(event.type);
    if (it != handlers_.end()) {
        for (const auto& handler_info : it->second) {
            try {
                handler_info.handler(event);
            }
            catch (...) {
                // Silently catch exceptions to prevent one handler from breaking others
                // In production, log this
            }
        }
    }
}

void EventBus::Clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    handlers_.clear();
}

} // namespace jester

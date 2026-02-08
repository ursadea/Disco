#pragma once

#include "core/types.h"
#include <functional>
#include <unordered_map>
#include <vector>
#include <mutex>
#include <any>

namespace jester {

struct Event {
    EventType type;
    std::any data;
    std::chrono::steady_clock::time_point timestamp;
    
    Event() : timestamp(std::chrono::steady_clock::now()) {}
    explicit Event(EventType t) : type(t), timestamp(std::chrono::steady_clock::now()) {}
    Event(EventType t, std::any d) : type(t), data(std::move(d)), timestamp(std::chrono::steady_clock::now()) {}
};

class EventBus {
public:
    using EventHandler = std::function<void(const Event&)>;
    using HandlerId = size_t;
    
    EventBus() = default;
    ~EventBus() = default;
    
    // Prevent copying
    EventBus(const EventBus&) = delete;
    EventBus& operator=(const EventBus&) = delete;
    
    HandlerId Subscribe(EventType type, EventHandler handler);
    void Unsubscribe(EventType type, HandlerId handler_id);
    void Publish(const Event& event);
    void Clear();
    
private:
    struct HandlerInfo {
        HandlerId id;
        EventHandler handler;
    };
    
    std::unordered_map<EventType, std::vector<HandlerInfo>> handlers_;
    std::mutex mutex_;
    HandlerId next_handler_id_ = 1;
};

} // namespace jester

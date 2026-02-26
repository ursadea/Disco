#pragma once

#include <queue>
#include <mutex>
#include <optional>

namespace disco {

/**
 * @brief Thread-safe producer-consumer queue for audio samples and other data.
 * 
 * Lock-based implementation suitable for audio streaming at 16kHz.
 * For this use case, a mutex-based approach is sufficient and simpler than lock-free variants.
 */
template<typename T>
class ThreadSafeQueue {
public:
    ThreadSafeQueue() = default;
    ~ThreadSafeQueue() = default;

    // Non-copyable, non-movable
    ThreadSafeQueue(const ThreadSafeQueue&) = delete;
    ThreadSafeQueue& operator=(const ThreadSafeQueue&) = delete;
    ThreadSafeQueue(ThreadSafeQueue&&) = delete;
    ThreadSafeQueue& operator=(ThreadSafeQueue&&) = delete;

    /**
     * @brief Push a value onto the queue.
     * Thread-safe.
     */
    void Push(T value) {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push(std::move(value));
    }

    /**
     * @brief Push a value while bounding queue growth.
     *
     * If the queue already contains max_size items, the oldest item is dropped
     * before pushing the new one. This is intended for high-frequency debug UI
     * streams where recency is more important than completeness.
     */
    void PushBounded(T value, size_t max_size) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (max_size > 0 && queue_.size() >= max_size) {
            queue_.pop();
        }
        queue_.push(std::move(value));
    }

    /**
     * @brief Try to pop a value from the queue.
     * @param out Output parameter to receive the value
     * @return true if a value was popped, false if queue was empty
     * Thread-safe.
     */
    bool TryPop(T& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (queue_.empty()) {
            return false;
        }
        out = std::move(queue_.front());
        queue_.pop();
        return true;
    }

    /**
     * @brief Get the current size of the queue.
     * Thread-safe.
     */
    size_t Size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size();
    }

    /**
     * @brief Check if the queue is empty.
     * Thread-safe.
     */
    bool Empty() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.empty();
    }

    /**
     * @brief Clear all elements from the queue.
     * Thread-safe.
     */
    void Clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        std::queue<T> empty;
        std::swap(queue_, empty);
    }

private:
    std::queue<T> queue_;
    mutable std::mutex mutex_;
};

} // namespace disco

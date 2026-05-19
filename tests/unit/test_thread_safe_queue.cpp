#include <gtest/gtest.h>
#include "util/thread_safe_queue.h"
#include <atomic>
#include <thread>
#include <chrono>

using namespace disco;

TEST(ThreadSafeQueueTest, PushPopBasic) {
    ThreadSafeQueue<int> q;
    q.Push(1);
    q.Push(2);

    int v = 0;
    ASSERT_TRUE(q.TryPop(v));
    EXPECT_EQ(v, 1);
    ASSERT_TRUE(q.TryPop(v));
    EXPECT_EQ(v, 2);
    EXPECT_FALSE(q.TryPop(v));
}

TEST(ThreadSafeQueueTest, PushBoundedDropsOldest) {
    ThreadSafeQueue<int> q;
    q.PushBounded(10, 3);
    q.PushBounded(20, 3);
    q.PushBounded(30, 3);
    q.PushBounded(40, 3); // should drop 10

    int v = 0;
    ASSERT_TRUE(q.TryPop(v));
    EXPECT_EQ(v, 20);
    ASSERT_TRUE(q.TryPop(v));
    EXPECT_EQ(v, 30);
    ASSERT_TRUE(q.TryPop(v));
    EXPECT_EQ(v, 40);
    EXPECT_FALSE(q.TryPop(v));
}

TEST(ThreadSafeQueueTest, PushBoundedMaxZeroBehavesAsUnbounded) {
    ThreadSafeQueue<int> q;
    q.PushBounded(1, 0);
    q.PushBounded(2, 0);
    q.PushBounded(3, 0);

    EXPECT_EQ(q.Size(), 3u);
}

TEST(ThreadSafeQueueTest, ConcurrentPushPop) {
    ThreadSafeQueue<int> q;
    const int N = 500;
    std::atomic<int> popped{0};

    // Producer pushes N items from a background thread
    std::thread producer([&]() {
        for (int i = 0; i < N; ++i)
            q.Push(i);
    });

    // Consumer spins popping until it has received all N items
    std::thread consumer([&]() {
        int val = 0;
        auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (popped.load() < N &&
               std::chrono::steady_clock::now() < deadline) {
            if (q.TryPop(val))
                popped.fetch_add(1);
            else
                std::this_thread::yield();
        }
    });

    producer.join();
    consumer.join();

    // Drain any items the consumer missed due to the deadline
    int val = 0;
    while (q.TryPop(val))
        popped.fetch_add(1);

    EXPECT_EQ(popped.load(), N) << "Items lost or duplicated under concurrent push/pop";
    EXPECT_EQ(q.Size(), 0u);
}

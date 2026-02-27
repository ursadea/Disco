#include <gtest/gtest.h>
#include "util/thread_safe_queue.h"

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

// Unit tests for uvpp Timer: one-shot, periodic, and close semantics
// (exactly-once completion, close-before-fire, double close).
#include <gtest/gtest.h>
#include "EventLoop.hpp"
#include "Timer.hpp"
#include <atomic>

// One-shot timer fires exactly once; stopping the loop from the callback.
TEST(TimerTest, OneShot) {
    uv::EventLoop loop;
    std::atomic<int> fired{0};

    uv::Timer timer(&loop, 50, 0, [&](uv::Timer*) {
        fired++;
        loop.stop();
    });
    timer.start();

    loop.run();
    EXPECT_EQ(fired.load(), 1);
}

// Periodic timer fires repeatedly until the loop is stopped externally.
TEST(TimerTest, PeriodicFiresRepeatedly) {
    uv::EventLoop loop;
    std::atomic<int> fired{0};

    uv::Timer timer(&loop, 20, 20, [&](uv::Timer*) {
        fired++;
        if (fired.load() >= 3) {
            loop.stop();
        }
    });
    timer.start();

    loop.run();
    EXPECT_GE(fired.load(), 3);
}

// setTimerRepeat changes the period: first fire at 20ms, subsequent at 60ms.
TEST(TimerTest, SetRepeat) {
    uv::EventLoop loop;
    std::atomic<int> fired{0};

    uv::Timer timer(&loop, 20, 20, [&](uv::Timer*) {
        fired++;
        if (fired.load() == 1) {
            timer.setTimerRepeat(60);
        }
        if (fired.load() >= 2) {
            loop.stop();
        }
    });
    timer.start();

    loop.run();
    EXPECT_EQ(fired.load(), 2);
}

// close(cb) completion fires exactly once for a single close; the callback
// must NOT fire after close; a double close() must neither crash nor re-run
// the close handshake (notify may repeat, close path is idempotent).
TEST(TimerTest, CloseBeforeFire) {
    uv::EventLoop loop;
    std::atomic<int> fired{0};
    std::atomic<int> closeDone{0};

    uv::Timer timer(&loop, 2000, 0, [&](uv::Timer*) {
        fired++;
    });
    timer.start();
    timer.close([&](uv::Timer*) {
        closeDone++;
    });
    timer.close([&](uv::Timer*) {
        closeDone++;
    });

    // guard: the loop's internal async keeps uv_run alive, so stop explicitly
    uv::Timer guard(&loop, 500, 0, [&](uv::Timer*) {
        loop.stop();
    });
    guard.start();

    loop.run();
    EXPECT_EQ(fired.load(), 0);
    // one immediate notify (second close hits the already-closing handle)
    // plus one notify from the pending close completion
    EXPECT_EQ(closeDone.load(), 2);
}

// close() from inside the callback stops the period without re-firing.
TEST(TimerTest, CloseFromCallbackStopsPeriod) {
    uv::EventLoop loop;
    std::atomic<int> fired{0};
    std::atomic<int> closeDone{0};

    uv::Timer timer(&loop, 20, 20, [&](uv::Timer* t) {
        fired++;
        if (fired.load() >= 2) {
            t->close([&](uv::Timer*) {
                closeDone++;
                loop.stop();
            });
        }
    });
    timer.start();

    loop.run();
    EXPECT_EQ(fired.load(), 2);
    EXPECT_EQ(closeDone.load(), 1);
}

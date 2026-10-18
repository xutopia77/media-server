#include <gtest/gtest.h>
#include "EventLoop.hpp"
#include "Async.hpp"
#include <thread>
#include <chrono>
#include <future>
#include <atomic>

using namespace uv;

TEST(EventLoopTest, DefaultConstructor) {
    EventLoop loop;
    EXPECT_EQ(loop.getStatus(), EventLoop::Status::NotStarted);
    EXPECT_FALSE(loop.isStopped());
    EXPECT_NE(loop.handle(), nullptr);
}

TEST(EventLoopTest, DefaultLoop) {
    EventLoop* defaultLoop = EventLoop::DefaultLoop();
    EXPECT_NE(defaultLoop, nullptr);
    EXPECT_EQ(defaultLoop, EventLoop::DefaultLoop());
}

TEST(EventLoopTest, RunAndStop) {
    std::cout << "[TEST] Starting RunAndStop test" << std::endl;
    
    std::promise<bool> loopStarted;
    auto startedFuture = loopStarted.get_future();
    
    std::promise<bool> loopStopped;
    auto stoppedFuture = loopStopped.get_future();
    
    std::cout << "[TEST] Creating EventLoop" << std::endl;
    auto loop = std::make_shared<EventLoop>();
    std::cout << "[TEST] EventLoop created, status: " << (int)loop->getStatus() << std::endl;
    EXPECT_EQ(loop->getStatus(), EventLoop::Status::NotStarted);
    
    std::cout << "[TEST] Creating loop thread" << std::endl;
    std::thread loopThread([&]() {
        std::cout << "[THREAD] Loop thread started" << std::endl;
        
        std::cout << "[THREAD] Setting loopStarted promise" << std::endl;
        loopStarted.set_value(true);
        
        std::cout << "[THREAD] About to call loop->run()" << std::endl;
        loop->run();
        std::cout << "[THREAD] loop->run() returned" << std::endl;
        
        std::cout << "[THREAD] Setting loopStopped promise" << std::endl;
        loopStopped.set_value(true);
        std::cout << "[THREAD] Loop thread exiting" << std::endl;
    });
    
    std::cout << "[TEST] Waiting for loop to start..." << std::endl;
    startedFuture.wait();
    std::cout << "[TEST] Loop started confirmed" << std::endl;
    
    std::cout << "[TEST] Sleeping for 100ms" << std::endl;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    std::cout << "[TEST] About to call loop->stop()" << std::endl;
    int result = loop->stop();
    std::cout << "[TEST] loop->stop() returned: " << result << std::endl;
    EXPECT_EQ(result, 0);
    
    std::cout << "[TEST] Waiting for async callback to execute..." << std::endl;
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    std::cout << "[TEST] Checking if thread is joinable" << std::endl;
    EXPECT_TRUE(loopThread.joinable());
    std::cout << "[TEST] About to join loop thread" << std::endl;
    loopThread.join();
    std::cout << "[TEST] Loop thread joined" << std::endl;
    
    EXPECT_EQ(loop->getStatus(), EventLoop::Status::Stopped);
    EXPECT_TRUE(loop->isStopped());
    
    std::cout << "[TEST] Waiting for loopStopped promise" << std::endl;
    EXPECT_TRUE(stoppedFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    std::cout << "[TEST] Loop stopped confirmed" << std::endl;
    std::cout << "[TEST] RunAndStop test completed" << std::endl;
}

TEST(EventLoopTest, RunNoWait) {
    EventLoop loop;
    EXPECT_EQ(loop.getStatus(), EventLoop::Status::NotStarted);
    
    int result = loop.runNoWait();
    EXPECT_GE(result, 0);
    EXPECT_EQ(loop.getStatus(), EventLoop::Status::NotStarted);
}

TEST(EventLoopTest, RunNoWaitMultipleTimes) {
    EventLoop loop;
    
    for (int i = 0; i < 10; ++i) {
        int result = loop.runNoWait();
        EXPECT_GE(result, 0);
        EXPECT_EQ(loop.getStatus(), EventLoop::Status::NotStarted);
    }
}

TEST(EventLoopTest, IsRunInLoopThread) {
    auto loop = std::make_shared<EventLoop>();

    std::promise<bool> loopStarted;
    auto startedFuture = loopStarted.get_future();

    std::promise<bool> checkedInLoop;
    auto inLoopFuture = checkedInLoop.get_future();

    std::thread loopThread([&]() {
        loopStarted.set_value(true);
        loop->run();
    });

    // wait until the loop is actually running (status is set inside run())
    startedFuture.wait();
    while (loop->getStatus() != EventLoop::Status::Started) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    // checked from an external thread: must be false
    EXPECT_FALSE(loop->isRunInLoopThread());

    // checked from inside the loop thread: must be true
    loop->runInThisLoop([&]() {
        checkedInLoop.set_value(loop->isRunInLoopThread());
    });
    EXPECT_TRUE(inLoopFuture.get());

    loop->stop();
    loopThread.join();
}

TEST(EventLoopTest, RunInThisLoopFromSameThread) {
    std::promise<bool> taskExecuted;
    auto executedFuture = taskExecuted.get_future();
    
    auto loop = std::make_shared<EventLoop>();
    
    std::thread loopThread([&]() {
        loop->runInThisLoop([&]() {
            taskExecuted.set_value(true);
            EXPECT_TRUE(loop->isRunInLoopThread());
        });
        
        loop->run();
    });
    
    EXPECT_TRUE(executedFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    
    loop->stop();
    loopThread.join();
}

TEST(EventLoopTest, RunInThisLoopFromDifferentThread) {
    std::promise<bool> loopStarted;
    auto startedFuture = loopStarted.get_future();
    
    std::promise<bool> taskExecuted;
    auto executedFuture = taskExecuted.get_future();
    
    auto loop = std::make_shared<EventLoop>();
    
    std::thread loopThread([&]() {
        loopStarted.set_value(true);
        loop->run();
    });
    
    startedFuture.wait();
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    std::thread taskThread([&]() {
        loop->runInThisLoop([&]() {
            taskExecuted.set_value(true);
        });
    });
    
    EXPECT_TRUE(executedFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    taskThread.join();
    
    loop->stop();
    loopThread.join();
}

TEST(EventLoopTest, RunInThisLoopWithNullCallback) {
    EventLoop loop;
    
    EXPECT_NO_THROW({
        loop.runInThisLoop(nullptr);
    });
}

TEST(EventLoopTest, GetErrorMessage) {
    const char* msg = EventLoop::GetErrorMessage(0);
    EXPECT_NE(msg, nullptr);
    
    const char* disconnectedMsg = EventLoop::GetErrorMessage(-1);
    EXPECT_NE(disconnectedMsg, nullptr);
    EXPECT_NE(std::string(disconnectedMsg).find("disconnected"), std::string::npos);
}

TEST(EventLoopTest, MultipleEventLoops) {
    std::promise<bool> loop1Started;
    auto loop1StartedFuture = loop1Started.get_future();
    
    std::promise<bool> loop2Started;
    auto loop2StartedFuture = loop2Started.get_future();
    
    auto loop1 = std::make_shared<EventLoop>();
    auto loop2 = std::make_shared<EventLoop>();
    
    std::thread loop1Thread([&]() {
        loop1Started.set_value(true);
        loop1->run();
    });
    
    std::thread loop2Thread([&]() {
        loop2Started.set_value(true);
        loop2->run();
    });
    
    loop1StartedFuture.wait();
    loop2StartedFuture.wait();
    
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    loop1->stop();
    loop2->stop();
    
    loop1Thread.join();
    loop2Thread.join();
}

TEST(EventLoopTest, StopWithoutRun) {
    EventLoop loop;
    
    int result = loop.stop();
    EXPECT_EQ(result, -1);
    EXPECT_EQ(loop.getStatus(), EventLoop::Status::NotStarted);
}

TEST(EventLoopTest, StopAfterRun) {
    std::promise<bool> loopStarted;
    auto startedFuture = loopStarted.get_future();
    
    std::promise<bool> loopStopped;
    auto stoppedFuture = loopStopped.get_future();
    
    auto loop = std::make_shared<EventLoop>();
    
    std::thread loopThread([&]() {
        loopStarted.set_value(true);
        
        std::thread stopThread([&]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            int result = loop->stop();
            EXPECT_EQ(result, 0);
        });
        
        loop->run();
        loopStopped.set_value(true);
        stopThread.join();
    });
    
    startedFuture.wait();
    EXPECT_TRUE(stoppedFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    loopThread.join();
}

TEST(EventLoopTest, AsyncTaskInLoop) {
    std::promise<bool> loopStarted;
    auto startedFuture = loopStarted.get_future();
    
    std::promise<bool> asyncTaskExecuted;
    auto asyncExecutedFuture = asyncTaskExecuted.get_future();
    
    auto loop = std::make_shared<EventLoop>();
    
    std::thread loopThread([&]() {
        loopStarted.set_value(true);
        loop->run();
    });
    
    startedFuture.wait();
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    std::thread taskThread([&]() {
        loop->runInThisLoop([&]() {
            asyncTaskExecuted.set_value(true);
        });
    });
    
    EXPECT_TRUE(asyncExecutedFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    taskThread.join();
    
    loop->stop();
    loopThread.join();
}

TEST(EventLoopTest, MultipleAsyncTasks) {
    std::promise<bool> loopStarted;
    auto startedFuture = loopStarted.get_future();
    
    std::atomic<int> taskCount{0};
    const int totalTasks = 10;
    std::promise<bool> allTasksExecuted;
    auto allExecutedFuture = allTasksExecuted.get_future();
    
    auto loop = std::make_shared<EventLoop>();
    
    std::thread loopThread([&]() {
        loopStarted.set_value(true);
        loop->run();
    });
    
    startedFuture.wait();
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    for (int i = 0; i < totalTasks; ++i) {
        std::thread taskThread([loop, &taskCount, totalTasks, &allTasksExecuted]() {
            loop->runInThisLoop([&]() {
                int count = ++taskCount;
                if (count == totalTasks) {
                    allTasksExecuted.set_value(true);
                }
            });
        });
        taskThread.detach();
    }
    
    EXPECT_TRUE(allExecutedFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    EXPECT_EQ(taskCount.load(), totalTasks);
    
    loop->stop();
    loopThread.join();
}

TEST(EventLoopTest, EventLoopLifecycle) {
    std::promise<bool> created;
    auto createdFuture = created.get_future();
    
    std::promise<bool> started;
    auto startedFuture = started.get_future();
    
    std::promise<bool> stopped;
    auto stoppedFuture = stopped.get_future();
    
    std::promise<bool> destroyed;
    auto destroyedFuture = destroyed.get_future();
    
    {
        EventLoop loop;
        created.set_value(true);
        EXPECT_EQ(loop.getStatus(), EventLoop::Status::NotStarted);
        
        std::thread loopThread([&]() {
            started.set_value(true);
            loop.run();
            stopped.set_value(true);
        });
        
        startedFuture.wait();
        // run() sets the Started status after the promise above is fulfilled,
        // so wait for the transition instead of checking it immediately
        while (loop.getStatus() != EventLoop::Status::Started) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        EXPECT_EQ(loop.getStatus(), EventLoop::Status::Started);
        EXPECT_FALSE(loop.isStopped());
        
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        int result = loop.stop();
        EXPECT_EQ(result, 0);
        
        loopThread.join();
    }
    
    destroyed.set_value(true);
    
    EXPECT_TRUE(createdFuture.get());
    EXPECT_TRUE(startedFuture.get());
    EXPECT_TRUE(stoppedFuture.get());
    EXPECT_TRUE(destroyedFuture.get());
}

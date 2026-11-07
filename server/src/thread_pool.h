#pragma once

#include <condition_variable>
#include <cstddef>
#include <deque>
#include <functional>
#include <future>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

// Bounded work queue with a fixed set of worker threads.
//
// Tasks run exactly once. A task's exception is stored in its future instead
// of stopping the pool. shutdown() rejects new work, drains the queue, joins
// the workers, and is safe to call more than once.
class ThreadPool {
public:
    ThreadPool(std::size_t workers, std::size_t capacity);
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    // Waits for a free queue slot. Throws std::runtime_error after shutdown.
    std::future<void> submit(std::function<void()> task);

    // Returns no future when the queue is full or the pool is shut down.
    std::optional<std::future<void>> try_submit(std::function<void()> task);

    void shutdown();

private:
    void worker_loop();

    const std::size_t capacity_;
    std::vector<std::thread> workers_;
    std::mutex mutex_;
    std::condition_variable not_empty_;
    std::condition_variable not_full_;
    std::deque<std::packaged_task<void()>> queue_;
    bool stopping_ = false;
};

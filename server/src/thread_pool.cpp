#include "thread_pool.h"

#include <stdexcept>
#include <utility>

ThreadPool::ThreadPool(std::size_t workers, std::size_t capacity)
    : capacity_(capacity) {
    if (workers == 0 || capacity == 0) {
        throw std::invalid_argument("thread pool needs workers and queue capacity");
    }

    workers_.reserve(workers);
    for (std::size_t i = 0; i < workers; ++i) {
        workers_.emplace_back([this] { worker_loop(); });
    }
}

ThreadPool::~ThreadPool() {
    shutdown();
}

std::future<void> ThreadPool::submit(std::function<void()> task) {
    std::packaged_task<void()> packaged(std::move(task));
    auto result = packaged.get_future();

    {
        std::unique_lock lock(mutex_);
        not_full_.wait(lock, [this] { return stopping_ || queue_.size() < capacity_; });
        if (stopping_) {
            throw std::runtime_error("thread pool is shut down");
        }
        queue_.push_back(std::move(packaged));
    }

    not_empty_.notify_one();
    return result;
}

std::optional<std::future<void>> ThreadPool::try_submit(std::function<void()> task) {
    std::packaged_task<void()> packaged(std::move(task));
    auto result = packaged.get_future();

    {
        std::lock_guard lock(mutex_);
        if (stopping_ || queue_.size() >= capacity_) {
            return std::nullopt;
        }
        queue_.push_back(std::move(packaged));
    }

    not_empty_.notify_one();
    return result;
}

void ThreadPool::shutdown() {
    {
        std::lock_guard lock(mutex_);
        stopping_ = true;
    }
    not_empty_.notify_all();
    not_full_.notify_all();

    for (auto& worker : workers_) {
        if (worker.joinable()) {
            worker.join();
        }
    }
}

void ThreadPool::worker_loop() {
    for (;;) {
        std::packaged_task<void()> task;
        {
            std::unique_lock lock(mutex_);
            not_empty_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
            if (queue_.empty()) {
                return;
            }
            task = std::move(queue_.front());
            queue_.pop_front();
        }

        not_full_.notify_one();
        task();
    }
}

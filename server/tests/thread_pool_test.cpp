#include "doctest/doctest.h"

#include <atomic>
#include <future>
#include <stdexcept>
#include <thread>
#include <vector>

#include "thread_pool.h"

TEST_CASE("runs every submitted task exactly once") {
    constexpr int task_count = 500;
    ThreadPool pool(4, 64);
    std::vector<std::atomic<int>> runs(task_count);
    for (auto& run : runs) run.store(0);

    std::vector<std::future<void>> futures;
    for (int i = 0; i < task_count; ++i) {
        futures.push_back(pool.submit([&runs, i] { runs[i].fetch_add(1); }));
    }
    for (auto& future : futures) future.get();
    pool.shutdown();

    bool all_once = true;
    for (const auto& run : runs) all_once = all_once && run.load() == 1;
    CHECK(all_once);
}

TEST_CASE("bounds the queue and rejects when full") {
    ThreadPool pool(1, 1);
    std::promise<void> started;
    auto started_future = started.get_future();
    std::promise<void> release;
    auto gate = release.get_future().share();

    auto running = pool.submit([&started, gate] {
        started.set_value();
        gate.wait();
    });
    started_future.wait();

    auto queued = pool.try_submit([] {});
    REQUIRE(queued.has_value());
    CHECK_FALSE(pool.try_submit([] {}).has_value());

    release.set_value();
    running.get();
    queued->get();
    pool.shutdown();
}

TEST_CASE("draining shutdown runs queued tasks") {
    ThreadPool pool(1, 8);
    std::promise<void> started;
    auto started_future = started.get_future();
    std::promise<void> release;
    auto gate = release.get_future().share();

    auto blocker = pool.submit([&started, gate] {
        started.set_value();
        gate.wait();
    });
    started_future.wait();

    std::atomic<int> completed{0};
    for (int i = 0; i < 5; ++i) {
        pool.submit([&completed] { completed.fetch_add(1); });
    }

    std::promise<void> shutdown_done;
    auto shutdown_future = shutdown_done.get_future();
    std::thread stopper([&pool, &shutdown_done] {
        pool.shutdown();
        shutdown_done.set_value();
    });

    release.set_value();
    blocker.get();
    shutdown_future.wait();
    stopper.join();

    CHECK(completed.load() == 5);
}

TEST_CASE("propagates task exceptions through futures") {
    ThreadPool pool(2, 4);

    auto failing = pool.submit([] { throw std::runtime_error("boom"); });
    CHECK_THROWS_AS(failing.get(), std::runtime_error);

    auto healthy = pool.submit([] {});
    CHECK_NOTHROW(healthy.get());
    pool.shutdown();
}

TEST_CASE("rejects work after shutdown") {
    ThreadPool pool(1, 1);
    pool.shutdown();

    CHECK_THROWS_AS(pool.submit([] {}), std::runtime_error);
    CHECK_FALSE(pool.try_submit([] {}).has_value());
}

TEST_CASE("requires at least one worker and one queue slot") {
    CHECK_THROWS_AS(ThreadPool(0, 1), std::invalid_argument);
    CHECK_THROWS_AS(ThreadPool(1, 0), std::invalid_argument);
}

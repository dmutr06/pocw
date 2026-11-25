#include "concurrent_map.h"

#include <doctest/doctest.h>

#include <atomic>
#include <map>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

std::vector<std::string> make_keys(int count) {
    std::vector<std::string> keys;
    for (int i = 0; i < count; ++i) {
        keys.push_back("key" + std::to_string(i));
    }
    return keys;
}

}  // namespace

TEST_CASE("shard count rounds up to a power of two") {
    CHECK(ConcurrentMap<int>(1).shard_count() == 1);
    CHECK(ConcurrentMap<int>(5).shard_count() == 8);
    CHECK(ConcurrentMap<int>(16).shard_count() == 16);
    CHECK(ConcurrentMap<int>(0).shard_count() == 1);

    const ConcurrentMap<int> map(8);
    for (const auto& key : make_keys(200)) {
        CHECK(map.shard_of(key) < 8);
        CHECK(map.shard_of(key) == shard_for_hash(hash_key(key), map.shard_count()));
    }
}

TEST_CASE("single-threaded upsert and find behave like a table") {
    ConcurrentMap<int> map(4);
    CHECK_FALSE(map.find("a").has_value());
    map.upsert("a", [](int& value) { value = 1; });
    map.upsert("a", [](int& value) { value += 2; });
    map.upsert("", [](int& value) { value = 9; });
    CHECK(map.find("a") == 3);
    CHECK(map.find("") == 9);
    CHECK_FALSE(map.find("b").has_value());
}

TEST_CASE("concurrent upserts lose no updates") {
    ConcurrentMap<int> map(8);
    const auto keys = make_keys(1000);
    std::vector<std::thread> threads;
    for (int t = 0; t < 8; ++t) {
        threads.emplace_back([&map, &keys] {
            for (int round = 0; round < 1000; ++round) {
                map.upsert(keys[round], [](int& value) { ++value; });
            }
            for (const auto& key : keys) {
                for (int i = 0; i < 999; ++i) map.upsert(key, [](int& value) { ++value; });
            }
        });
    }
    for (auto& thread : threads) thread.join();

    for (const auto& key : keys) {
        CHECK(map.find(key) == 8000);
    }
}

TEST_CASE("parallel batches equal the same updates from one thread") {
    const auto keys = make_keys(3000);
    auto batch_for = [&keys](int part) {
        std::vector<std::pair<std::string_view, int>> batch;
        for (int i = part; i < static_cast<int>(keys.size()); i += 3) {
            batch.emplace_back(keys[i], part + 1);
            batch.emplace_back(keys[(i * 7) % keys.size()], 10);
        }
        return batch;
    };
    auto add = [](int& value, const int& amount) { value += amount; };

    ConcurrentMap<int> serial(16);
    for (int part = 0; part < 6; ++part) {
        const auto batch = batch_for(part % 3);
        serial.upsert_batch<int>(batch, add);
    }

    ConcurrentMap<int> parallel(16);
    std::vector<std::thread> threads;
    for (int part = 0; part < 6; ++part) {
        threads.emplace_back([&parallel, &batch_for, &add, part] {
            const auto batch = batch_for(part % 3);
            parallel.upsert_batch<int>(batch, add);
        });
    }
    for (auto& thread : threads) thread.join();

    for (const auto& key : keys) {
        CHECK(parallel.find(key) == serial.find(key));
    }
}

TEST_CASE("readers never observe a torn value while writers update") {
    struct Pair {
        long left = 0;
        long right = 0;
    };
    ConcurrentMap<Pair> map(4);
    const auto keys = make_keys(64);
    std::atomic<bool> stop{false};
    std::atomic<int> torn{0};

    std::vector<std::thread> threads;
    for (int w = 0; w < 2; ++w) {
        threads.emplace_back([&] {
            for (int round = 0; round < 2000; ++round) {
                map.upsert(keys[round % keys.size()], [](Pair& pair) {
                    ++pair.left;
                    ++pair.right;
                });
            }
        });
    }
    for (int r = 0; r < 2; ++r) {
        threads.emplace_back([&] {
            while (!stop.load()) {
                for (const auto& key : keys) {
                    if (const auto pair = map.find(key); pair && pair->left != pair->right) ++torn;
                }
            }
        });
    }
    threads[0].join();
    threads[1].join();
    stop = true;
    threads[2].join();
    threads[3].join();

    CHECK(torn.load() == 0);
}

TEST_CASE("into_shards returns every key exactly once") {
    ConcurrentMap<int> map(8);
    const auto keys = make_keys(1000);
    for (int i = 0; i < 1000; ++i) {
        map.upsert(keys[i], [i](int& value) { value = i; });
    }

    auto shards = std::move(map).into_shards();
    REQUIRE(shards.size() == 8);
    std::map<std::string, int> seen;
    for (std::size_t shard = 0; shard < shards.size(); ++shard) {
        shards[shard].for_each([&](const std::string& key, int& value) {
            ++seen[key];
            CHECK(shard_for_hash(hash_key(key), 8) == shard);
            CHECK(value == std::stoi(key.substr(3)));
        });
    }
    CHECK(seen.size() == 1000);
    for (const auto& [key, count] : seen) {
        CHECK(count == 1);
    }
}

TEST_CASE("batches with precomputed hashes equal batches that hash keys") {
    const auto keys = make_keys(2000);
    std::vector<std::pair<std::string_view, int>> plain;
    std::vector<HashedEntry<int>> hashed;
    for (int i = 0; i < 2000; ++i) {
        plain.emplace_back(keys[i], i);
        hashed.push_back({keys[i], hash_key(keys[i]), i});
    }
    auto add = [](int& value, const int& amount) { value += amount; };

    ConcurrentMap<int> by_key(8);
    by_key.upsert_batch<int>(plain, add);
    ConcurrentMap<int> by_hash(8);
    by_hash.upsert_batch<int>(std::span<const HashedEntry<int>>(hashed), add);

    for (const auto& key : keys) {
        CHECK(by_hash.find(key) == by_key.find(key));
    }
}

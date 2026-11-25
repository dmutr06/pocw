#pragma once

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "hash_table.h"

// Shard for a key hash. The top bits choose the shard and the low bits choose
// the slot inside it, so every shard's table stays evenly filled.
inline std::size_t shard_for_hash(std::uint64_t hash, std::size_t shard_count) noexcept {
    if (shard_count <= 1) return 0;
    return static_cast<std::size_t>(hash >> (64 - std::countr_zero(shard_count)));
}

// One batch entry whose key hash the caller already computed with hash_key.
template <typename Arg>
struct HashedEntry {
    std::string_view key;
    std::uint64_t hash;
    Arg argument;
};

// Sharded map in the style of Rust's DashMap: each shard is our open-addressing
// HashTable behind its own read/write lock. Every operation holds at most one
// shard lock at a time, so the map cannot deadlock.
template <typename V>
class ConcurrentMap {
public:
    explicit ConcurrentMap(std::size_t shard_count)
        : shard_count_(std::bit_ceil(std::max<std::size_t>(1, shard_count))),
          shards_(std::make_unique<Shard[]>(shard_count_)) {}

    // Runs update(V&) under the shard's exclusive lock, inserting a default V first if needed.
    template <typename F>
    void upsert(std::string_view key, F&& update) {
        const std::uint64_t hash = hash_key(key);
        Shard& shard = shards_[shard_for_hash(hash, shard_count_)];
        const std::unique_lock lock(shard.mutex);
        update(shard.table.get_or_insert(key, hash));
    }

    // Applies update(V&, const Arg&) to each entry, locking each touched shard once.
    template <typename Arg, typename F>
    void upsert_batch(std::span<const std::pair<std::string_view, Arg>> entries, F&& update) {
        std::vector<HashedEntry<Arg>> hashed;
        hashed.reserve(entries.size());
        for (const auto& [key, argument] : entries) {
            hashed.push_back({key, hash_key(key), argument});
        }
        upsert_batch<Arg>(std::span<const HashedEntry<Arg>>(hashed), std::forward<F>(update));
    }

    // Same, with hashes precomputed by the caller so each key is hashed once.
    template <typename Arg, typename F>
    void upsert_batch(std::span<const HashedEntry<Arg>> entries, F&& update) {
        // Counting sort of entry positions by shard.
        std::vector<std::size_t> starts(shard_count_ + 1, 0);
        for (const auto& entry : entries) {
            ++starts[shard_for_hash(entry.hash, shard_count_) + 1];
        }
        for (std::size_t shard = 0; shard < shard_count_; ++shard) {
            starts[shard + 1] += starts[shard];
        }
        std::vector<std::size_t> order(entries.size());
        std::vector<std::size_t> next(starts.begin(), starts.end() - 1);
        for (std::size_t i = 0; i < entries.size(); ++i) {
            order[next[shard_for_hash(entries[i].hash, shard_count_)]++] = i;
        }

        for (std::size_t shard = 0; shard < shard_count_; ++shard) {
            if (starts[shard] == starts[shard + 1]) continue;
            Shard& target = shards_[shard];
            const std::unique_lock lock(target.mutex);
            for (std::size_t k = starts[shard]; k < starts[shard + 1]; ++k) {
                const auto& entry = entries[order[k]];
                update(target.table.get_or_insert(entry.key, entry.hash), entry.argument);
            }
        }
    }

    // Copies the value under the shard's shared lock.
    std::optional<V> find(std::string_view key) const {
        const std::uint64_t hash = hash_key(key);
        const Shard& shard = shards_[shard_for_hash(hash, shard_count_)];
        const std::shared_lock lock(shard.mutex);
        const V* value = shard.table.find(key, hash);
        return value ? std::optional<V>(*value) : std::nullopt;
    }

    std::size_t shard_count() const noexcept { return shard_count_; }

    std::size_t shard_of(std::string_view key) const noexcept {
        return shard_for_hash(hash_key(key), shard_count_);
    }

    // Moves the tables out in shard order; the map must no longer be in use.
    std::vector<HashTable<V>> into_shards() && {
        std::vector<HashTable<V>> tables;
        tables.reserve(shard_count_);
        for (std::size_t shard = 0; shard < shard_count_; ++shard) {
            tables.push_back(std::move(shards_[shard].table));
        }
        return tables;
    }

private:
    // Padded to 128 bytes, the cache line of Apple M-series cores (64 on most x86),
    // so neighbouring shard locks never falsely share a line.
    struct alignas(128) Shard {
        mutable std::shared_mutex mutex;
        HashTable<V> table;
    };

    std::size_t shard_count_;
    std::unique_ptr<Shard[]> shards_;
};

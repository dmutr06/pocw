#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// 64-bit FNV-1a over the key bytes, then the splitmix64 finalizer so both the
// high bits (shard choice) and the low bits (slot choice) are well mixed.
inline std::uint64_t hash_key(std::string_view key) noexcept {
    std::uint64_t hash = 0xcbf29ce484222325ULL;
    for (const char byte : key) {
        hash ^= static_cast<unsigned char>(byte);
        hash *= 0x100000001b3ULL;
    }
    hash ^= hash >> 30;
    hash *= 0xbf58476d1ce4e5b9ULL;
    hash ^= hash >> 27;
    hash *= 0x94d049bb133111ebULL;
    hash ^= hash >> 31;
    return hash;
}

// Single-threaded open-addressing table from strings to V with linear probing.
// Capacity is a power of two and the load factor stays at or below 0.7, so a
// probe always reaches an empty slot. Insert-only: there is no deletion.
// Key is std::string (owns its bytes) or std::string_view (the caller keeps the
// bytes alive for the table's lifetime).
template <typename V, typename Key = std::string>
class HashTable {
public:
    HashTable() : slots_(min_capacity) {}

    V& operator[](std::string_view key) { return get_or_insert(key, hash_key(key)); }

    // The caller supplies hash_key(key), so a key is hashed once for shard and slot.
    V& get_or_insert(std::string_view key, std::uint64_t hash) {
        std::size_t slot = probe(key, hash);
        if (slots_[slot].occupied) return slots_[slot].value;
        // Grow only for a real insertion, then find the new empty slot.
        if ((size_ + 1) * 10 > slots_.size() * 7) {
            rehash(slots_.size() * 2);
            slot = probe(key, hash);
        }
        Slot& fresh = slots_[slot];
        fresh.occupied = true;
        fresh.hash = hash;
        fresh.key = Key(key);
        ++size_;
        return fresh.value;
    }

    const V* find(std::string_view key) const { return find(key, hash_key(key)); }

    const V* find(std::string_view key, std::uint64_t hash) const {
        const Slot& slot = slots_[probe(key, hash)];
        return slot.occupied ? &slot.value : nullptr;
    }

    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return slots_.size(); }

    // Grows once so that `entries` keys fit without further rehashing.
    void reserve(std::size_t entries) {
        std::size_t target = slots_.size();
        while (entries * 10 > target * 7) {
            target *= 2;
        }
        if (target != slots_.size()) rehash(target);
    }

    template <typename F>
    void for_each(F&& visit) {
        for (Slot& slot : slots_) {
            if (slot.occupied) visit(static_cast<const Key&>(slot.key), slot.value);
        }
    }

    template <typename F>
    void for_each(F&& visit) const {
        for (const Slot& slot : slots_) {
            if (slot.occupied) visit(slot.key, slot.value);
        }
    }

    // visit(const Key&, std::uint64_t hash, const V&): reuses the stored hash.
    template <typename F>
    void for_each_hashed(F&& visit) const {
        for (const Slot& slot : slots_) {
            if (slot.occupied) visit(slot.key, slot.hash, slot.value);
        }
    }

private:
    static constexpr std::size_t min_capacity = 16;

    struct Slot {
        std::uint64_t hash = 0;
        Key key{};
        V value{};
        bool occupied = false;
    };

    // Slot holding `key`, or the empty slot where it would be inserted. The load
    // factor bound guarantees an empty slot, so the probe terminates.
    std::size_t probe(std::string_view key, std::uint64_t hash) const {
        const std::size_t mask = slots_.size() - 1;
        std::size_t slot = hash & mask;
        while (slots_[slot].occupied &&
               (slots_[slot].hash != hash || std::string_view(slots_[slot].key) != key)) {
            slot = (slot + 1) & mask;
        }
        return slot;
    }

    // Reinserts entries by their stored hash; keys are never rehashed.
    void rehash(std::size_t capacity) {
        std::vector<Slot> old(capacity);
        old.swap(slots_);
        const std::size_t mask = capacity - 1;
        for (Slot& entry : old) {
            if (!entry.occupied) continue;
            std::size_t slot = entry.hash & mask;
            while (slots_[slot].occupied) {
                slot = (slot + 1) & mask;
            }
            slots_[slot] = std::move(entry);
        }
    }

    std::vector<Slot> slots_;
    std::size_t size_ = 0;
};

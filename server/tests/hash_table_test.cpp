#include "hash_table.h"

#include <doctest/doctest.h>

#include <map>
#include <string>
#include <vector>

TEST_CASE("an empty table finds nothing") {
    HashTable<int> table;
    CHECK(table.size() == 0);
    CHECK(table.find("missing") == nullptr);
}

TEST_CASE("stores and finds values") {
    HashTable<int> table;
    table["alpha"] = 1;
    table["beta"] = 2;

    REQUIRE(table.find("alpha") != nullptr);
    CHECK(*table.find("alpha") == 1);
    CHECK(*table.find("beta") == 2);
    CHECK(table.find("gamma") == nullptr);
    CHECK(table.size() == 2);

    table["alpha"] += 10;
    CHECK(*table.find("alpha") == 11);
    CHECK(table.size() == 2);
}

TEST_CASE("an empty string is a valid key") {
    HashTable<int> table;
    table[""] = 7;
    REQUIRE(table.find("") != nullptr);
    CHECK(*table.find("") == 7);
    CHECK(table.find("x") == nullptr);
}

TEST_CASE("grows while keeping every entry and the load factor bound") {
    HashTable<int> table;
    for (int i = 0; i < 10000; ++i) {
        table["key" + std::to_string(i)] = i;
        CHECK(table.size() * 10 <= table.capacity() * 7);
    }
    CHECK(table.size() == 10000);
    for (int i = 0; i < 10000; ++i) {
        const int* value = table.find("key" + std::to_string(i));
        REQUIRE(value != nullptr);
        CHECK(*value == i);
    }
}

TEST_CASE("capacity is a power of two and reserve avoids growth") {
    HashTable<int> table;
    table.reserve(1000);
    const auto reserved = table.capacity();
    CHECK((reserved & (reserved - 1)) == 0);
    CHECK(reserved >= 16);
    for (int i = 0; i < 1000; ++i) {
        table[std::to_string(i)] = i;
    }
    CHECK(table.capacity() == reserved);
}

TEST_CASE("colliding keys are all stored, including wrap-around") {
    HashTable<int> table;
    const auto last_slot = table.capacity() - 1;
    // Same start slot for every key: the probe run wraps from the last slot to the first.
    for (int i = 0; i < 8; ++i) {
        table.get_or_insert("k" + std::to_string(i), last_slot) = i;
    }
    for (int i = 0; i < 8; ++i) {
        const int* value = table.find("k" + std::to_string(i), last_slot);
        REQUIRE(value != nullptr);
        CHECK(*value == i);
    }
    CHECK(table.find("absent", last_slot) == nullptr);

    // Growth keeps colliding keys reachable.
    for (int i = 8; i < 100; ++i) {
        table.get_or_insert("k" + std::to_string(i), last_slot) = i;
    }
    for (int i = 0; i < 100; ++i) {
        const int* value = table.find("k" + std::to_string(i), last_slot);
        REQUIRE(value != nullptr);
        CHECK(*value == i);
    }
}

TEST_CASE("for_each visits every entry exactly once") {
    HashTable<int> table;
    for (int i = 0; i < 500; ++i) {
        table["w" + std::to_string(i)] = i;
    }
    std::map<std::string, int> seen;
    table.for_each([&seen](const std::string& key, int& value) {
        ++seen[key];
        value *= 2;
    });
    CHECK(seen.size() == 500);
    for (const auto& [key, count] : seen) {
        CHECK(count == 1);
    }

    const auto& view = table;
    int total = 0;
    view.for_each([&total](const std::string&, const int& value) { total += value; });
    CHECK(total == 2 * (499 * 500 / 2));
}

TEST_CASE("hash_key is deterministic and sensitive to every byte") {
    CHECK(hash_key("parallel") == hash_key("parallel"));
    CHECK(hash_key("parallel") != hash_key("parallem"));
    CHECK(hash_key("") != hash_key(std::string(1, '\0')));
    CHECK(hash_key("ab") != hash_key("ba"));
}

TEST_CASE("moves values out with the table") {
    HashTable<std::vector<int>> table;
    table["list"].push_back(3);
    HashTable<std::vector<int>> moved = std::move(table);
    REQUIRE(moved.find("list") != nullptr);
    CHECK(*moved.find("list") == std::vector<int>{3});
}

TEST_CASE("string_view keys refer to caller-owned text") {
    const std::string text = "red green red";
    HashTable<int, std::string_view> table;
    ++table[std::string_view(text).substr(0, 3)];
    ++table[std::string_view(text).substr(4, 5)];
    ++table[std::string_view(text).substr(10, 3)];
    CHECK(table.size() == 2);
    CHECK(*table.find("red") == 2);
    CHECK(*table.find("green") == 1);
}

TEST_CASE("for_each_hashed reports each key with its stored hash") {
    HashTable<int> table;
    for (int i = 0; i < 100; ++i) table["h" + std::to_string(i)] = i;
    int visited = 0;
    table.for_each_hashed([&visited](const std::string& key, std::uint64_t hash, const int&) {
        CHECK(hash == hash_key(key));
        ++visited;
    });
    CHECK(visited == 100);
}

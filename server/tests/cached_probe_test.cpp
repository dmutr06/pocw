#include "doctest/doctest.h"

#include <chrono>

#include "cached_probe.h"

TEST_CASE("probe result is cached until the ttl expires") {
    auto now = std::chrono::steady_clock::time_point{};
    int calls = 0;
    bool answer = true;
    CachedProbe probe(
        [&] {
            ++calls;
            return answer;
        },
        std::chrono::seconds(5), [&] { return now; });

    CHECK(probe.get());
    CHECK(probe.get());
    CHECK(calls == 1);

    answer = false;
    now += std::chrono::seconds(4);
    CHECK(probe.get());
    CHECK(calls == 1);

    now += std::chrono::seconds(2);
    CHECK_FALSE(probe.get());
    CHECK(calls == 2);
}

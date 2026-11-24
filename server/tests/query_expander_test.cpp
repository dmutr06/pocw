#include "doctest/doctest.h"

#include <atomic>
#include <chrono>
#include <future>
#include <optional>
#include <string>
#include <utility>

#include "query_expander.h"

namespace {

class FakeGenerator : public TextGenerator {
public:
    explicit FakeGenerator(std::optional<std::string> output) : output_(std::move(output)) {}

    std::optional<std::string> generate(const std::string& prompt) override {
        last_prompt = prompt;
        return output_;
    }

    std::string last_prompt;

private:
    std::optional<std::string> output_;
};

class BlockingGenerator : public TextGenerator {
public:
    BlockingGenerator(std::shared_future<void> gate, std::promise<void> entered)
        : gate_(std::move(gate)), entered_(std::move(entered)) {}

    std::optional<std::string> generate(const std::string&) override {
        ++calls;
        if (!signalled_) {
            signalled_ = true;
            entered_.set_value();
        }
        gate_.wait();
        return "extra";
    }

    std::atomic<int> calls{0};

private:
    std::shared_future<void> gate_;
    std::promise<void> entered_;
    bool signalled_ = false;
};

constexpr auto long_timeout = std::chrono::seconds(10);

}  // namespace

TEST_CASE("parse_expansion_terms keeps only new lowercase deduplicated terms") {
    const auto terms = parse_expansion_terms("Concurrency, multithreading, PARALLEL, concurrency",
                                             "parallel computing", 10);
    CHECK(terms == std::vector<std::string>{"concurrency", "multithreading"});
}

TEST_CASE("parse_expansion_terms splits phrases and ignores punctuation") {
    const auto terms = parse_expansion_terms("thread pool\nmutex-lock!", "threads", 10);
    CHECK(terms == std::vector<std::string>{"thread", "pool", "mutex", "lock"});
}

TEST_CASE("parse_expansion_terms is bounded") {
    const auto terms = parse_expansion_terms("a1 b2 c3 d4 e5", "query", 3);
    CHECK(terms == std::vector<std::string>{"a1", "b2", "c3"});
}

TEST_CASE("parse_expansion_terms rejects oversized output") {
    const std::string huge(5000, 'x');
    CHECK(parse_expansion_terms(huge, "query", 5).empty());
}

TEST_CASE("expansion adds terms and keeps the query") {
    FakeGenerator generator("concurrency, multithreading");
    QueryExpander expander(generator, {});

    const auto result = expander.expand("parallel computing");
    CHECK_FALSE(result.fallback);
    CHECK(result.reason == FallbackReason::none);
    CHECK(result.added_terms == std::vector<std::string>{"concurrency", "multithreading"});
    const std::string ending = "Query: parallel computing\nWords:";
    REQUIRE(generator.last_prompt.size() > ending.size());
    CHECK(generator.last_prompt.compare(generator.last_prompt.size() - ending.size(), ending.size(),
                                        ending) == 0);
}

TEST_CASE("generation failure falls back to the original query") {
    FakeGenerator generator(std::nullopt);
    QueryExpander expander(generator, {});

    const auto result = expander.expand("parallel computing");
    CHECK(result.fallback);
    CHECK(result.reason == FallbackReason::unavailable);
    CHECK(result.added_terms.empty());
}

TEST_CASE("unusable output falls back") {
    for (const char* output : {"", "   ", "!!! ???", "parallel, computing"}) {
        FakeGenerator generator{std::string(output)};
        QueryExpander expander(generator, {});

        const auto result = expander.expand("parallel computing");
        CHECK(result.fallback);
        CHECK(result.reason == FallbackReason::unusable);
        CHECK(result.added_terms.empty());
    }
}

TEST_CASE("a slow generation times out and falls back") {
    std::promise<void> gate;
    std::promise<void> entered;
    BlockingGenerator generator(gate.get_future().share(), std::move(entered));
    QueryExpander expander(generator, {std::chrono::milliseconds(20), 2});

    const auto result = expander.expand("parallel");
    CHECK(result.fallback);
    CHECK(result.reason == FallbackReason::timeout);

    gate.set_value();
}

TEST_CASE("a full queue falls back without waiting") {
    std::promise<void> gate;
    std::promise<void> entered;
    auto entered_future = entered.get_future();
    BlockingGenerator generator(gate.get_future().share(), std::move(entered));
    QueryExpander expander(generator, {std::chrono::milliseconds(20), 1});

    // The first request occupies the worker, the second fills the queue.
    CHECK(expander.expand("one").reason == FallbackReason::timeout);
    entered_future.wait();
    CHECK(expander.expand("two").reason == FallbackReason::timeout);

    const auto result = expander.expand("three");
    CHECK(result.fallback);
    CHECK(result.reason == FallbackReason::busy);

    gate.set_value();
}

TEST_CASE("fallback carries the documented warning") {
    FakeGenerator generator(std::nullopt);
    QueryExpander expander(generator, {});

    CHECK(expander.expand("x").warning == "Expansion unavailable; searching original keywords");
}

TEST_CASE("concurrent expansions all complete") {
    FakeGenerator generator("extra");
    QueryExpander expander(generator, {long_timeout, 8});

    for (int i = 0; i < 20; ++i) {
        CHECK(expander.expand("query").added_terms == std::vector<std::string>{"extra"});
    }
}

TEST_CASE("requests abandoned while queued never reach the generator") {
    std::promise<void> gate;
    std::promise<void> entered;
    auto entered_future = entered.get_future();
    BlockingGenerator generator(gate.get_future().share(), std::move(entered));
    {
        QueryExpander expander(generator, {std::chrono::milliseconds(20), 2});

        CHECK(expander.expand("one").reason == FallbackReason::timeout);
        entered_future.wait();
        CHECK(expander.expand("two").reason == FallbackReason::timeout);

        gate.set_value();
    }  // destruction drains the queue

    CHECK(generator.calls == 1);
}

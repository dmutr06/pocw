#pragma once

#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "thread_pool.h"

class TextGenerator {
public:
    virtual ~TextGenerator() = default;
    virtual std::optional<std::string> generate(const std::string& prompt) = 0;
};

enum class FallbackReason {
    none,
    busy,
    timeout,
    unavailable,
    unusable,
};

struct ExpansionResult {
    std::vector<std::string> added_terms;
    bool fallback = false;
    FallbackReason reason = FallbackReason::none;
    std::string warning;
};

// Tokenizes generator output with the search tokenizer and keeps the first
// `max_terms` distinct terms that are not already in `query`. Oversized output
// is rejected.
std::vector<std::string> parse_expansion_terms(std::string_view output, std::string_view query,
                                               std::size_t max_terms);

struct ExpanderConfig {
    std::chrono::milliseconds timeout{10000};
    std::size_t queue_capacity = 4;
    std::size_t max_terms = 5;
};

// Runs one generation at a time on its own worker, away from indexing and
// request threads. Requests beyond the bounded queue fall back immediately.
// The generator must outlive the expander.
class QueryExpander {
public:
    QueryExpander(TextGenerator& generator, ExpanderConfig config);

    // Never throws; every failure becomes a fallback with a warning.
    ExpansionResult expand(const std::string& query);

private:
    TextGenerator& generator_;
    const ExpanderConfig config_;
    ThreadPool pool_;
};

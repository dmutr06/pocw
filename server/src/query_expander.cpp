#include "query_expander.h"

#include <atomic>
#include <future>
#include <memory>
#include <unordered_set>
#include <utility>

#include "tokenizer.h"

namespace {

constexpr std::size_t max_output_size = 2000;
constexpr const char* fallback_warning = "Expansion unavailable; searching original keywords";

ExpansionResult fallback(FallbackReason reason) {
    ExpansionResult result;
    result.fallback = true;
    result.reason = reason;
    result.warning = fallback_warning;
    return result;
}

std::string make_prompt(const std::string& query) {
    return "List up to 5 English words related to the search query below. "
           "Answer with a comma-separated list of single words and nothing else.\n"
           "Query: " +
           query;
}

}

std::vector<std::string> parse_expansion_terms(std::string_view output, std::string_view query,
                                               std::size_t max_terms) {
    if (output.size() > max_output_size) return {};

    std::unordered_set<std::string> seen;
    for (auto& term : tokenize(query)) seen.insert(std::move(term));

    std::vector<std::string> added;
    for (auto& term : tokenize(output)) {
        if (added.size() == max_terms) break;
        if (seen.insert(term).second) added.push_back(std::move(term));
    }
    return added;
}

QueryExpander::QueryExpander(TextGenerator& generator, ExpanderConfig config)
    : generator_(generator),
      config_(config),
      pool_(1, std::max<std::size_t>(1, config.queue_capacity)) {}

ExpansionResult QueryExpander::expand(const std::string& query) {
    auto output = std::make_shared<std::promise<std::optional<std::string>>>();
    auto answer = output->get_future();
    auto abandoned = std::make_shared<std::atomic<bool>>(false);

    // The task owns its promise, so a timed-out request is safe. A request
    // abandoned before it starts is skipped instead of spending a generation.
    const auto admitted = pool_.try_submit([this, output, abandoned, prompt = make_prompt(query)] {
        if (abandoned->load()) {
            output->set_value(std::nullopt);
            return;
        }
        try {
            output->set_value(generator_.generate(prompt));
        } catch (...) {
            output->set_value(std::nullopt);
        }
    });
    if (!admitted) return fallback(FallbackReason::busy);

    if (answer.wait_for(config_.timeout) != std::future_status::ready) {
        abandoned->store(true);
        return fallback(FallbackReason::timeout);
    }

    const auto text = answer.get();
    if (!text) return fallback(FallbackReason::unavailable);

    auto terms = parse_expansion_terms(*text, query, config_.max_terms);
    if (terms.empty()) return fallback(FallbackReason::unusable);

    ExpansionResult result;
    result.added_terms = std::move(terms);
    return result;
}

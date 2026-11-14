#pragma once

#include <cstddef>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "document_source.h"
#include "index.h"
#include "ranking.h"

enum class IndexState {
    empty,
    building,
    ready,
    failed,
};

struct IndexStats {
    std::size_t documents = 0;
    double index_build_time_ms = 0.0;
    std::size_t threads_used = 0;
    IndexState state = IndexState::empty;
};

struct BuildSummary {
    std::size_t documents_indexed = 0;
    double time_ms = 0.0;
};

// Weight of a query-expansion term relative to a term the user typed. With at
// most five added terms, all of them together weigh 1.5 original terms, so a
// document matching the user's words ranks above one matching only
// suggestions.
constexpr double expanded_term_weight = 0.3;

class BuildInProgress : public std::runtime_error {
public:
    BuildInProgress() : std::runtime_error("index build already running") {}
};

class IndexUnavailable : public std::runtime_error {
public:
    explicit IndexUnavailable(const std::string& message) : std::runtime_error(message) {}
};

// Owns the build lifecycle and the published index. One build may run at a
// time. Searches copy the published pointer and never hold the lifecycle lock
// while ranking or reading documents.
class SearchService {
public:
    SearchService(DocumentSource& documents, std::size_t max_workers);

    // Throws std::invalid_argument for a bad worker count, BuildInProgress for
    // an overlapping build, or std::runtime_error when the build fails.
    BuildSummary build(std::size_t threads);

    std::vector<SearchResult> keyword_search(std::string_view query, std::size_t limit) const;

    std::vector<SearchResult> expanded_search(std::string_view query,
                                              const std::vector<std::string>& expanded_terms,
                                              std::size_t limit) const;

    void ensure_available() const;

    IndexStats stats() const;
    std::size_t max_workers() const noexcept;

private:
    std::shared_ptr<const Index> published() const;

    DocumentSource& documents_;
    const std::size_t max_workers_;

    mutable std::mutex lifecycle_mutex_;
    std::shared_ptr<const Index> index_;
    IndexStats stats_;
};

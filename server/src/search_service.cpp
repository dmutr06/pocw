#include "search_service.h"

#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <string>
#include <utility>

SearchService::SearchService(DocumentSource& documents, std::size_t max_workers)
    : documents_(documents), max_workers_(std::max<std::size_t>(1, max_workers)) {}

BuildSummary SearchService::build(std::size_t threads) {
    if (threads == 0 || threads > max_workers_) {
        throw std::invalid_argument("threads must be a positive integer within the worker limit");
    }

    {
        std::lock_guard lock(lifecycle_mutex_);
        if (stats_.state == IndexState::building) {
            throw BuildInProgress();
        }
        stats_.state = IndexState::building;
        index_.reset();
    }

    const auto started = std::chrono::steady_clock::now();
    try {
        const auto document_ids = documents_.list();
        auto index = Index::build(
            document_ids,
            [this](std::string_view id) { return documents_.read(id); },
            threads);
        const std::size_t documents_indexed = index.document_count();
        const double elapsed = std::chrono::duration<double, std::milli>(
                                   std::chrono::steady_clock::now() - started)
                                   .count();

        auto published = std::make_shared<Index>(std::move(index));
        {
            std::lock_guard lock(lifecycle_mutex_);
            index_ = std::move(published);
            stats_ = IndexStats{documents_indexed, elapsed, threads, IndexState::ready};
        }
        return BuildSummary{documents_indexed, elapsed};
    } catch (...) {
        {
            std::lock_guard lock(lifecycle_mutex_);
            stats_.state = IndexState::failed;
        }
        throw;
    }
}

std::shared_ptr<const Index> SearchService::published() const {
    std::shared_ptr<const Index> index;
    bool building = false;
    {
        std::lock_guard lock(lifecycle_mutex_);
        index = index_;
        building = stats_.state == IndexState::building;
    }
    if (!index) {
        if (building) throw IndexUnavailable("Index build in progress");
        throw IndexUnavailable("Build the index before searching");
    }
    return index;
}

void SearchService::ensure_available() const {
    published();
}

std::vector<SearchResult> SearchService::keyword_search(std::string_view query,
                                                        std::size_t limit) const {
    const auto index = published();
    return rank(*index, query, limit,
                [this](std::string_view id) { return documents_.read(id); });
}

std::vector<SearchResult> SearchService::expanded_search(
    std::string_view query, const std::vector<std::string>& expanded_terms,
    std::size_t limit) const {
    const auto index = published();
    return rank_expanded(*index, query, expanded_terms, expanded_term_weight, limit,
                         [this](std::string_view id) { return documents_.read(id); });
}

IndexStats SearchService::stats() const {
    std::lock_guard lock(lifecycle_mutex_);
    return stats_;
}

std::size_t SearchService::max_workers() const noexcept {
    return max_workers_;
}

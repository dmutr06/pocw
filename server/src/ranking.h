#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "index.h"

struct SearchResult {
    std::string document_id;
    double score = 0.0;
    std::string snippet;
};

using DocumentReader = std::function<std::string(std::string_view)>;

// BM25 (k1 = 1.2, b = 0.75) over OR-matched query terms. Results are ordered by score descending,
// then document ID ascending, and cut to `limit`.
std::vector<SearchResult> rank(const Index& index, std::string_view query, std::size_t limit,
                               const DocumentReader& read_document);

// Like rank, with extra terms from query expansion. Each expanded term's
// contribution is multiplied by `expanded_weight` (0..1) so the user's own
// words dominate; an expanded term that repeats a query term keeps full
// weight and is counted once. Snippets anchor on query terms first.
std::vector<SearchResult> rank_expanded(const Index& index, std::string_view query,
                                        const std::vector<std::string>& expanded_terms,
                                        double expanded_weight, std::size_t limit,
                                        const DocumentReader& read_document);

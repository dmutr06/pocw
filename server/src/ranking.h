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

// TF-IDF over OR-matched query terms. Results are ordered by score descending,
// then document ID ascending, and cut to `limit`.
std::vector<SearchResult> rank(const Index& index, std::string_view query, std::size_t limit,
                               const DocumentReader& read_document);

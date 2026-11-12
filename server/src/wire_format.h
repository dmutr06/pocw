#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "crow/crow_all.h"

#include "ranking.h"

constexpr std::size_t max_body_size = 1024 * 1024;
constexpr std::size_t max_query_length = 512;
constexpr std::size_t result_limit = 20;

std::string trim_ascii(std::string_view text);

// Reads and validates the `query` field: a string that is nonempty after
// trimming and at most max_query_length characters. Stores the trimmed query
// and returns no value, or returns the error message.
std::optional<std::string> read_query(const crow::json::rvalue& body, std::string& query);

crow::json::wvalue results_to_json(const std::vector<SearchResult>& results);

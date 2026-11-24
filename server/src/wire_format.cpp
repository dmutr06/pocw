#include "wire_format.h"

#include <utility>

namespace {

std::size_t utf8_length(std::string_view text) {
    std::size_t characters = 0;
    for (const char byte : text) {
        if ((static_cast<unsigned char>(byte) & 0xC0) != 0x80) ++characters;
    }
    return characters;
}

}  // namespace

std::string trim_ascii(std::string_view text) {
    const auto is_space = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; };

    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && is_space(text[begin])) ++begin;
    while (end > begin && is_space(text[end - 1])) --end;
    return std::string(text.substr(begin, end - begin));
}

std::optional<std::string> read_query(const crow::json::rvalue& body, std::string& query) {
    if (!body.has("query") || body["query"].t() != crow::json::type::String) {
        return "query must be a nonempty string";
    }

    query = trim_ascii(static_cast<std::string>(body["query"].s()));
    if (query.empty()) return "query must be a nonempty string";
    if (utf8_length(query) > max_query_length) return "query must be at most 512 characters";
    return std::nullopt;
}

crow::json::wvalue results_to_json(const std::vector<SearchResult>& results) {
    crow::json::wvalue::list list;
    list.reserve(results.size());
    for (const auto& result : results) {
        crow::json::wvalue item;
        item["doc_id"] = result.document_id;
        item["score"] = result.score;
        item["snippet"] = result.snippet;
        list.push_back(std::move(item));
    }
    return crow::json::wvalue(std::move(list));
}

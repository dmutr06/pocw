#include "ranking.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_set>
#include <vector>

#include "tokenizer.h"

namespace {

constexpr std::size_t snippet_length = 160;
constexpr std::size_t snippet_lead = 60;

bool is_ascii_alphanumeric(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

bool is_ascii_space(unsigned char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
}

bool is_utf8_continuation(unsigned char c) {
    return (c & 0xC0) == 0x80;
}

std::string lowercase_ascii(std::string_view text) {
    std::string result;
    result.reserve(text.size());
    for (const char byte : text) {
        const auto c = static_cast<unsigned char>(byte);
        result.push_back(c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a')
                                              : static_cast<char>(c));
    }
    return result;
}

std::string normalize_whitespace(std::string_view text) {
    std::string result;
    result.reserve(text.size());
    bool pending_space = false;
    for (const char byte : text) {
        const auto c = static_cast<unsigned char>(byte);
        if (is_ascii_space(c)) {
            pending_space = !result.empty();
        } else {
            if (pending_space) {
                result.push_back(' ');
                pending_space = false;
            }
            result.push_back(byte);
        }
    }
    return result;
}

std::size_t find_term(std::string_view text, std::string_view term) {
    std::size_t position = text.find(term);
    while (position != std::string_view::npos) {
        const bool starts_term = position == 0 || !is_ascii_alphanumeric(
                                                       static_cast<unsigned char>(text[position - 1]));
        const std::size_t after = position + term.size();
        const bool ends_term = after == text.size() || !is_ascii_alphanumeric(
                                                          static_cast<unsigned char>(text[after]));
        if (starts_term && ends_term) return position;
        position = text.find(term, position + 1);
    }
    return std::string_view::npos;
}

std::string make_snippet(std::string_view text, const std::vector<std::string>& terms) {
    const std::string normalized = normalize_whitespace(text);
    if (normalized.empty()) return {};

    const std::string lowered = lowercase_ascii(normalized);
    std::size_t match = std::string::npos;
    for (const auto& term : terms) {
        const std::size_t position = find_term(lowered, term);
        if (position < match) match = position;
    }

    const std::size_t anchor = match == std::string::npos ? 0 : match;
    std::size_t start = anchor > snippet_lead ? anchor - snippet_lead : 0;
    while (start < normalized.size() &&
           is_utf8_continuation(static_cast<unsigned char>(normalized[start]))) {
        ++start;
    }
    std::size_t end = std::min(normalized.size(), start + snippet_length);
    while (end < normalized.size() &&
           is_utf8_continuation(static_cast<unsigned char>(normalized[end]))) {
        --end;
    }

    std::string snippet;
    if (start > 0) snippet += "...";
    snippet.append(normalized.substr(start, end - start));
    if (end < normalized.size()) snippet += "...";
    return snippet;
}

}

std::vector<SearchResult> rank(const Index& index, std::string_view query, std::size_t limit,
                               const DocumentReader& read_document) {
    std::vector<std::string> terms;
    std::unordered_set<std::string> seen;
    for (const auto& term : tokenize(query)) {
        if (seen.insert(term).second) {
            terms.push_back(term);
        }
    }

    if (terms.empty() || limit == 0 || index.document_count() == 0) {
        return {};
    }

    std::vector<double> scores(index.document_count(), 0.0);
    for (const auto& term : terms) {
        const auto& postings = index.postings(term);
        if (postings.empty()) continue;

        const double document_count = static_cast<double>(index.document_count());
        const double document_frequency = static_cast<double>(postings.size());
        const double idf = std::log((document_count + 1.0) / (document_frequency + 1.0)) + 1.0;
        for (const auto& posting : postings) {
            scores[posting.document] += static_cast<double>(posting.frequency) * idf;
        }
    }

    std::vector<std::size_t> matches;
    for (std::size_t document = 0; document < scores.size(); ++document) {
        if (scores[document] > 0.0) matches.push_back(document);
    }

    std::sort(matches.begin(), matches.end(), [&](std::size_t left, std::size_t right) {
        if (scores[left] != scores[right]) return scores[left] > scores[right];
        return index.document_id(left) < index.document_id(right);
    });

    if (matches.size() > limit) matches.resize(limit);

    std::vector<SearchResult> results;
    results.reserve(matches.size());
    for (const std::size_t document : matches) {
        const std::string& document_id = index.document_id(document);
        results.push_back(SearchResult{
            document_id,
            scores[document],
            make_snippet(read_document(document_id), terms),
        });
    }
    return results;
}

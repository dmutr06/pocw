#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace tokenizer_detail {

// Lowercase form of each ASCII alphanumeric byte; 0 for every separator byte.
constexpr std::array<char, 256> make_term_bytes() {
    std::array<char, 256> table{};
    for (int c = '0'; c <= '9'; ++c) table[c] = static_cast<char>(c);
    for (int c = 'a'; c <= 'z'; ++c) table[c] = static_cast<char>(c);
    for (int c = 'A'; c <= 'Z'; ++c) table[c] = static_cast<char>(c - 'A' + 'a');
    return table;
}

inline constexpr std::array<char, 256> term_bytes = make_term_bytes();

}  // namespace tokenizer_detail

// Splits text into lowercase ASCII alphanumeric terms. Every other byte,
// including non-ASCII, separates terms. Documents and queries use this rule.
std::vector<std::string> tokenize(std::string_view text);

// Same rule without copying terms: lowercases the term bytes of `text` in place
// and returns views into it, valid while `text` is alive and unmodified.
std::vector<std::string_view> tokenize_in_place(std::string& text);

// Same rule in one pass with no allocation: lowercases `text` in place, calls
// visit(std::string_view) for each term in order, and returns the term count.
template <typename F>
std::size_t for_each_term(std::string& text, F&& visit) {
    char* const data = text.data();
    const std::size_t size = text.size();
    std::size_t count = 0;
    std::size_t i = 0;
    while (i < size) {
        while (i < size && tokenizer_detail::term_bytes[static_cast<unsigned char>(data[i])] == 0) {
            ++i;
        }
        const std::size_t start = i;
        while (i < size) {
            const char lower = tokenizer_detail::term_bytes[static_cast<unsigned char>(data[i])];
            if (lower == 0) break;
            data[i++] = lower;
        }
        if (i > start) {
            visit(std::string_view(data + start, i - start));
            ++count;
        }
    }
    return count;
}

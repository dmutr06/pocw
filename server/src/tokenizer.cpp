#include "tokenizer.h"

std::vector<std::string_view> tokenize_in_place(std::string& text) {
    std::vector<std::string_view> tokens;
    for_each_term(text, [&tokens](std::string_view term) { tokens.push_back(term); });
    return tokens;
}

std::vector<std::string> tokenize(std::string_view text) {
    std::string buffer(text);
    const auto views = tokenize_in_place(buffer);
    return {views.begin(), views.end()};
}

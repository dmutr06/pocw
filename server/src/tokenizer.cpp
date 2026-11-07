#include "tokenizer.h"

namespace {

bool is_ascii_alphanumeric(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

}

std::vector<std::string> tokenize(std::string_view text) {
    std::vector<std::string> tokens;
    std::string current;

    for (const char byte : text) {
        const auto c = static_cast<unsigned char>(byte);
        if (is_ascii_alphanumeric(c)) {
            const char lower = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a')
                                                      : static_cast<char>(c);
            current.push_back(lower);
        } else if (!current.empty()) {
            tokens.push_back(std::move(current));
            current.clear();
        }
    }

    if (!current.empty()) {
        tokens.push_back(std::move(current));
    }
    return tokens;
}

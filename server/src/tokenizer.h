#pragma once

#include <string>
#include <string_view>
#include <vector>

// Splits text into lowercase ASCII alphanumeric terms. Every other byte,
// including non-ASCII, separates terms. Documents and queries use this rule.
std::vector<std::string> tokenize(std::string_view text);

#pragma once

#include <optional>
#include <string>
#include <vector>

struct Options {
    std::string server = "http://localhost:8080";
    std::string query;
    bool help = false;
};

// args excludes argv[0]. Returns nullopt on invalid usage.
std::optional<Options> parse_args(const std::vector<std::string>& args);

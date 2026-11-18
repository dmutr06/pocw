#pragma once

#include <chrono>
#include <iosfwd>
#include <string>
#include <vector>

// Exit codes: 0 success (including no matches), 1 request/response failure, 2 usage.
int run_cli(const std::vector<std::string>& args, std::ostream& out, std::ostream& err,
            std::chrono::milliseconds timeout = std::chrono::seconds(5));

#include "args.h"

#include <algorithm>
#include <regex>

namespace {
bool valid_server(std::string& url) {
    if (!url.empty() && url.back() == '/') url.pop_back();
    static const std::regex origin(
        R"(^http://([a-zA-Z0-9_.-]+|\[[a-fA-F0-9:.]+\])(:([0-9]{1,5}))?$)");
    std::smatch match;
    if (!std::regex_match(url, match, origin)) return false;
    if (match[3].matched) {
        const auto port = std::stoul(match[3].str());
        if (port == 0 || port > 65535) return false;
    }
    return true;
}
}  // namespace

std::optional<Options> parse_args(const std::vector<std::string>& args) {
    Options opts;
    bool have_query = false;
    bool have_server = false;
    bool options_enabled = true;
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (options_enabled && a == "--") {
            options_enabled = false;
        } else if (options_enabled && (a == "--help" || a == "-h")) {
            opts.help = true;
        } else if (options_enabled && a == "--server") {
            if (have_server || ++i == args.size()) return std::nullopt;
            have_server = true;
            opts.server = args[i];
        } else if (options_enabled && a.rfind("-", 0) == 0) {
            return std::nullopt;
        } else if (have_query) {
            return std::nullopt;
        } else {
            opts.query = a;
            have_query = true;
        }
    }
    if (!valid_server(opts.server)) return std::nullopt;
    if (opts.help) return opts;
    const auto first = opts.query.find_first_not_of(" \t\r\n\f\v");
    if (first == std::string::npos) return std::nullopt;
    opts.query = opts.query.substr(first, opts.query.find_last_not_of(" \t\r\n\f\v") - first + 1);
    const auto characters = std::count_if(opts.query.begin(), opts.query.end(),
                                          [](unsigned char c) { return (c & 0xc0) != 0x80; });
    if (characters > 512) return std::nullopt;
    return opts;
}

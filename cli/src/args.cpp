#include "args.h"

std::optional<Options> parse_args(const std::vector<std::string>& args) {
    Options opts;
    bool have_query = false;
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "--server") {
            if (++i == args.size()) return std::nullopt;
            opts.server = args[i];
        } else if (a.rfind("--", 0) == 0) {
            return std::nullopt;
        } else if (have_query) {
            return std::nullopt;
        } else {
            opts.query = a;
            have_query = true;
        }
    }
    if (opts.query.empty()) return std::nullopt;
    return opts;
}

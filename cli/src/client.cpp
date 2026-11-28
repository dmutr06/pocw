#include "client.h"

#include "args.h"
#include "crow/crow_all.h"
#include "httplib/httplib.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>

namespace {
// Bound both allocation and recursive JSON parsing for an untrusted server.
constexpr std::size_t max_response_bytes = 1024 * 1024;
constexpr const char* usage =
    "usage: search [--server http://HOST[:PORT]] [--] QUERY\n"
    "       search --help | -h\n"
    "Use -- before a query beginning with '-'.\n";

crow::json::rvalue parse_response(const std::string& body) {
    if (body.size() > max_response_bytes) throw std::runtime_error("response too large");
    int depth = 0;
    bool quoted = false, escaped = false;
    for (char c : body) {
        if (quoted) {
            if (escaped)
                escaped = false;
            else if (c == '\\')
                escaped = true;
            else if (c == '"')
                quoted = false;
        } else if (c == '"')
            quoted = true;
        else if (c == '{' || c == '[') {
            if (++depth > 64) throw std::runtime_error("response nesting too deep");
        } else if (c == '}' || c == ']')
            --depth;
    }
    auto json = crow::json::load(body);
    if (!json || json.t() != crow::json::type::Object)
        throw std::runtime_error("invalid JSON object");
    return json;
}

std::string text(const crow::json::rvalue& value) {
    if (value.t() != crow::json::type::String) throw std::runtime_error("expected string");
    // Never emit server-controlled terminal escape sequences or forged output lines.
    std::string result;
    constexpr char hex[] = "0123456789abcdef";
    for (unsigned char c : std::string(value.s())) {
        if (c < 0x20 || c == 0x7f) {
            result += "\\x";
            result += hex[c >> 4];
            result += hex[c & 15];
        } else
            result += static_cast<char>(c);
    }
    return result;
}

double number(const crow::json::rvalue& value) {
    if (value.t() != crow::json::type::Number) throw std::runtime_error("expected number");
    // Crow parses via iostreams, which turn an overflow into infinity on libc++ but into
    // the largest double on libstdc++. Reject both so out-of-range input fails everywhere.
    const double result = value.d();
    if (!(std::abs(result) < std::numeric_limits<double>::max()))
        throw std::runtime_error("expected finite number");
    return result;
}

std::string format_ms(double ms) {
    std::ostringstream output;
    output.imbue(std::locale::classic());
    if (ms < 10)
        output << std::fixed << std::setprecision(1) << ms;
    else
        output << std::llround(ms);  // rounds halves up, like Math.round
    output << " ms";
    return output.str();
}

std::string format_results(const crow::json::rvalue& json) {
    const auto time = number(json["time_ms"]);
    if (time < 0) throw std::runtime_error("negative timing");
    const auto& results = json["results"];
    if (results.t() != crow::json::type::List || results.size() > 20)
        throw std::runtime_error("invalid results array");
    std::ostringstream output;
    output.imbue(std::locale::classic());
    std::size_t rank = 0;
    for (const auto& result : results) {
        if (result.t() != crow::json::type::Object) throw std::runtime_error("invalid result");
        output << ++rank << ". " << text(result["doc_id"]) << " (score: " << std::fixed
               << std::setprecision(2) << number(result["score"]) << ")\n   "
               << text(result["snippet"]) << '\n';
    }
    const auto count = results.size();
    if (count == 0)
        output << "No documents matched";
    else
        output << count << (count == 1 ? " result" : " results");
    output << " in " << format_ms(time) << '\n';
    return output.str();
}

std::string error_detail(const std::string& body) {
    try {
        const auto json = parse_response(body);
        const auto& error = json["error"];
        if (error.t() != crow::json::type::Object) return {};
        return ": " + text(error["code"]) + ": " + text(error["message"]);
    } catch (const std::exception&) {
        return {};
    }
}
}  // namespace

int run_cli(const std::vector<std::string>& args, std::ostream& out, std::ostream& err,
            std::chrono::milliseconds timeout) {
    const auto options = parse_args(args);
    if (!options) {
        err << usage;
        return 2;
    }
    if (options->help) {
        out << usage;
        return 0;
    }
    try {
        httplib::Client client(options->server);
        client.set_connection_timeout(std::min(timeout, std::chrono::milliseconds(2000)));
        client.set_read_timeout(timeout);
        client.set_write_timeout(timeout);
        client.set_max_timeout(timeout);
        client.set_payload_max_length(max_response_bytes);
        client.set_follow_location(false);
        crow::json::wvalue request;
        request["query"] = options->query;
        request["mode"] = "keyword";
        const auto response = client.Post("/api/search", request.dump(), "application/json");
        if (!response) {
            err << "error: request failed: " << httplib::to_string(response.error()) << '\n';
            return 1;
        }
        if (response->status != 200) {
            err << "error: HTTP " << response->status << error_detail(response->body) << '\n';
            return 1;
        }
        // Validate the entire response before publishing anything to stdout.
        const auto output = format_results(parse_response(response->body));
        out << output;
        return 0;
    } catch (const std::exception&) {
        err << "error: invalid server response or request failure\n";
        return 1;
    }
}

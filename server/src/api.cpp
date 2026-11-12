#include "api.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "crow/crow_all.h"

#include "health.h"

namespace {

constexpr std::size_t max_body_size = 1024 * 1024;
constexpr std::size_t max_query_length = 512;
constexpr std::size_t result_limit = 20;

HttpResponse json_response(int status, crow::json::wvalue body) {
    return HttpResponse{status, body.dump(), "application/json"};
}

HttpResponse error_response(int status, std::string code, std::string message) {
    crow::json::wvalue error;
    error["code"] = std::move(code);
    error["message"] = std::move(message);

    crow::json::wvalue body;
    body["error"] = std::move(error);
    return json_response(status, std::move(body));
}

HttpResponse invalid_request(std::string message) {
    return error_response(400, "invalid_request", std::move(message));
}

std::string trim_ascii(std::string_view text) {
    const auto is_space = [](char c) {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r';
    };

    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && is_space(text[begin])) ++begin;
    while (end > begin && is_space(text[end - 1])) --end;
    return std::string(text.substr(begin, end - begin));
}

std::size_t utf8_length(std::string_view text) {
    std::size_t characters = 0;
    for (const char byte : text) {
        if ((static_cast<unsigned char>(byte) & 0xC0) != 0x80) ++characters;
    }
    return characters;
}

std::optional<crow::json::rvalue> parse_object(std::string_view body, HttpResponse& error) {
    if (body.size() > max_body_size) {
        error = invalid_request("request body must be at most 1 MiB");
        return std::nullopt;
    }

    auto parsed = crow::json::load(std::string(body));
    if (!parsed) {
        error = invalid_request("body must be valid JSON");
        return std::nullopt;
    }
    if (parsed.t() != crow::json::type::Object) {
        error = invalid_request("body must be a JSON object");
        return std::nullopt;
    }
    return parsed;
}

bool parse_threads(const crow::json::rvalue& body, std::size_t& threads, HttpResponse& error) {
    if (!body.has("threads")) {
        error = invalid_request("threads must be a positive integer");
        return false;
    }

    const auto& value = body["threads"];
    if (value.t() != crow::json::type::Number) {
        error = invalid_request("threads must be a positive integer");
        return false;
    }

    if (value.nt() == crow::json::num_type::Signed_integer) {
        const auto count = value.i();
        if (count <= 0) {
            error = invalid_request("threads must be a positive integer");
            return false;
        }
        threads = static_cast<std::size_t>(count);
        return true;
    }
    if (value.nt() == crow::json::num_type::Unsigned_integer) {
        const auto count = value.u();
        if (count == 0) {
            error = invalid_request("threads must be a positive integer");
            return false;
        }
        threads = static_cast<std::size_t>(count);
        return true;
    }

    error = invalid_request("threads must be a positive integer");
    return false;
}

bool parse_query(const crow::json::rvalue& body, std::string& query, HttpResponse& error) {
    if (!body.has("query") || body["query"].t() != crow::json::type::String) {
        error = invalid_request("query must be a nonempty string");
        return false;
    }

    query = trim_ascii(static_cast<std::string>(body["query"].s()));
    if (query.empty()) {
        error = invalid_request("query must be a nonempty string");
        return false;
    }
    if (utf8_length(query) > max_query_length) {
        error = invalid_request("query must be at most 512 characters");
        return false;
    }
    return true;
}

bool parse_mode(const crow::json::rvalue& body, HttpResponse& error) {
    if (!body.has("mode") || body["mode"].t() != crow::json::type::String) {
        error = invalid_request("mode must be keyword");
        return false;
    }
    if (static_cast<std::string>(body["mode"].s()) != "keyword") {
        error = invalid_request("mode must be keyword");
        return false;
    }
    return true;
}

const char* state_name(IndexState state) {
    switch (state) {
        case IndexState::empty: return "empty";
        case IndexState::building: return "building";
        case IndexState::ready: return "ready";
        case IndexState::failed: return "failed";
    }
    return "empty";
}

}

Api::Api(SearchService& service, std::function<bool()> ollama_available)
    : service_(service), ollama_available_(std::move(ollama_available)) {}

HttpResponse Api::health() const {
    return HttpResponse{200, health_json(ollama_available_()), "application/json"};
}

HttpResponse Api::build(std::string_view body) {
    HttpResponse error;
    const auto parsed = parse_object(body, error);
    if (!parsed) return error;

    std::size_t threads = 0;
    if (!parse_threads(*parsed, threads, error)) return error;
    if (threads > service_.max_workers()) {
        return invalid_request("threads must be a positive integer within the worker limit");
    }

    try {
        const auto summary = service_.build(threads);
        crow::json::wvalue response;
        response["status"] = "ok";
        response["documents_indexed"] = static_cast<std::uint64_t>(summary.documents_indexed);
        response["time_ms"] = summary.time_ms;
        return json_response(200, std::move(response));
    } catch (const BuildInProgress&) {
        return error_response(409, "build_in_progress", "Index build already running");
    } catch (const std::exception&) {
        return error_response(500, "build_failed", "Index build failed");
    }
}

HttpResponse Api::search(std::string_view body) const {
    HttpResponse error;
    const auto parsed = parse_object(body, error);
    if (!parsed) return error;

    std::string query;
    if (!parse_query(*parsed, query, error)) return error;
    if (!parse_mode(*parsed, error)) return error;

    const auto started = std::chrono::steady_clock::now();
    try {
        const auto results = service_.keyword_search(query, result_limit);
        const double elapsed = std::chrono::duration<double, std::milli>(
                                   std::chrono::steady_clock::now() - started)
                                   .count();

        crow::json::wvalue::list result_list;
        result_list.reserve(results.size());
        for (const auto& result : results) {
            crow::json::wvalue item;
            item["doc_id"] = result.document_id;
            item["score"] = result.score;
            item["snippet"] = result.snippet;
            result_list.push_back(std::move(item));
        }

        crow::json::wvalue response;
        response["results"] = std::move(result_list);
        response["time_ms"] = elapsed;
        return json_response(200, std::move(response));
    } catch (const IndexUnavailable& exception) {
        return error_response(503, "index_unavailable", exception.what());
    } catch (const std::exception&) {
        return error_response(500, "internal_error", "Search failed");
    }
}

HttpResponse Api::stats() const {
    const auto stats = service_.stats();

    crow::json::wvalue response;
    response["documents"] = static_cast<std::uint64_t>(stats.documents);
    response["index_build_time_ms"] = stats.index_build_time_ms;
    response["threads_used"] = static_cast<std::uint64_t>(stats.threads_used);
    response["index_state"] = state_name(stats.state);
    return json_response(200, std::move(response));
}

HttpResponse Api::route_error(int status) const {
    if (status == 405) {
        return error_response(405, "method_not_allowed", "Method not allowed");
    }
    return error_response(404, "not_found", "Not found");
}

HttpResponse Api::internal_error() const {
    return error_response(500, "internal_error", "Internal server error");
}

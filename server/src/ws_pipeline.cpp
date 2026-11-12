#include "ws_pipeline.h"

#include <chrono>
#include <exception>
#include <utility>
#include <vector>

#include "crow/crow_all.h"

#include "wire_format.h"

namespace {

std::string stage_message(const char* stage, crow::json::wvalue data) {
    crow::json::wvalue message;
    message["stage"] = stage;
    message["data"] = std::move(data);
    return message.dump();
}

std::string expansion_message(const std::string& original, const ExpansionResult& expansion) {
    crow::json::wvalue::list terms;
    for (const auto& term : expansion.added_terms) terms.emplace_back(term);

    crow::json::wvalue data;
    data["original"] = original;
    data["expanded_terms"] = crow::json::wvalue(std::move(terms));
    if (expansion.fallback) {
        data["fallback"] = true;
        data["warning"] = expansion.warning;
    }
    return stage_message("query_expansion", std::move(data));
}

std::string expanded_query(const std::string& original, const std::vector<std::string>& added) {
    std::string query = original;
    for (const auto& term : added) {
        query += ' ';
        query += term;
    }
    return query;
}

}

std::string stage_error(const std::string& code, const std::string& message) {
    crow::json::wvalue data;
    data["code"] = code;
    data["message"] = message;
    return stage_message("error", std::move(data));
}

SearchPipeline::SearchPipeline(SearchService& service, QueryExpander& expander)
    : service_(service), expander_(expander) {}

SearchPipeline::Outcome SearchPipeline::run(std::string_view message, const Send& send) const {
    const auto fail = [&send](const std::string& code, const std::string& text) {
        send(stage_error(code, text));
        return Outcome::error;
    };

    if (message.size() > max_body_size) {
        return fail("invalid_request", "request must be at most 1 MiB");
    }
    const auto parsed = crow::json::load(std::string(message));
    if (!parsed) return fail("invalid_request", "message must be valid JSON");
    if (parsed.t() != crow::json::type::Object) {
        return fail("invalid_request", "message must be a JSON object");
    }

    std::string query;
    if (const auto problem = read_query(parsed, query)) {
        return fail("invalid_request", *problem);
    }

    try {
        // Fail early: do not wait for Ollama when there is nothing to search.
        service_.ensure_available();

        const auto expansion = expander_.expand(query);
        if (!send(expansion_message(query, expansion))) return Outcome::disconnected;

        const auto started = std::chrono::steady_clock::now();
        const auto results =
            service_.keyword_search(expanded_query(query, expansion.added_terms), result_limit);
        const double elapsed = std::chrono::duration<double, std::milli>(
                                   std::chrono::steady_clock::now() - started)
                                   .count();

        crow::json::wvalue data;
        data["results"] = results_to_json(results);
        data["time_ms"] = elapsed;
        if (!send(stage_message("keyword_search", std::move(data)))) {
            return Outcome::disconnected;
        }

        crow::json::wvalue done;
        done["stage"] = "done";
        return send(done.dump()) ? Outcome::done : Outcome::disconnected;
    } catch (const IndexUnavailable& exception) {
        return fail("index_unavailable", exception.what());
    } catch (const std::exception&) {
        return fail("internal_error", "Search failed");
    }
}

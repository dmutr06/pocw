#include "ollama_client.h"

#include <utility>

#include "crow/crow_all.h"
#include "httplib/httplib.h"

namespace {

// The probe must stay short even when generation is allowed to be slow.
constexpr std::chrono::milliseconds probe_timeout{500};

void apply_timeout(httplib::Client& client, std::chrono::milliseconds timeout) {
    client.set_connection_timeout(timeout);
    client.set_read_timeout(timeout);
    client.set_write_timeout(timeout);
}

}  // namespace

OllamaClient::OllamaClient(OllamaConfig config) : config_(std::move(config)) {}

std::optional<std::string> OllamaClient::generate(const std::string& prompt) {
    crow::json::wvalue request;
    request["model"] = config_.model;
    request["prompt"] = prompt;
    request["stream"] = false;
    request["options"]["temperature"] = config_.temperature;
    request["options"]["seed"] = config_.seed;
    request["options"]["num_predict"] = config_.num_predict;

    httplib::Client client(config_.url);
    apply_timeout(client, config_.timeout);

    const auto response = client.Post("/api/generate", request.dump(), "application/json");
    if (!response || response->status != 200) return std::nullopt;

    const auto body = crow::json::load(response->body);
    if (!body || body.t() != crow::json::type::Object || !body.has("response") ||
        body["response"].t() != crow::json::type::String) {
        return std::nullopt;
    }
    return std::string(body["response"].s());
}

bool OllamaClient::reachable() const {
    httplib::Client client(config_.url);
    apply_timeout(client, std::min(config_.timeout, probe_timeout));

    const auto response = client.Get("/api/tags");
    return response && response->status == 200;
}

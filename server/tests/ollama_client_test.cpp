#include "doctest/doctest.h"

#include <future>
#include <memory>
#include <string>
#include <thread>

#include "crow/crow_all.h"
#include "httplib/httplib.h"

#include "ollama_client.h"

namespace {

class FakeOllama {
public:
    FakeOllama() {
        server_.Post("/api/generate",
                     [this](const httplib::Request& request, httplib::Response& response) {
                         last_body = request.body;
                         if (gate.valid()) gate.wait();
                         response.status = generate_status;
                         response.set_content(generate_body, "application/json");
                     });
        server_.Get("/api/tags", [](const httplib::Request&, httplib::Response& response) {
            response.set_content("{}", "application/json");
        });
        port = server_.bind_to_any_port("127.0.0.1");
        thread_ = std::thread([this] { server_.listen_after_bind(); });
        server_.wait_until_ready();
    }

    ~FakeOllama() { stop(); }

    void stop() {
        server_.stop();
        if (thread_.joinable()) thread_.join();
    }

    std::string url() const { return "http://127.0.0.1:" + std::to_string(port); }

    int port = 0;
    int generate_status = 200;
    std::string generate_body = R"({"response":"concurrency, threads"})";
    std::string last_body;
    std::shared_future<void> gate;

private:
    httplib::Server server_;
    std::thread thread_;
};

OllamaConfig config_for(const FakeOllama& fake) {
    OllamaConfig config;
    config.url = fake.url();
    config.model = "test-model";
    config.timeout = std::chrono::milliseconds(200);
    return config;
}

}  // namespace

TEST_CASE("generate returns the model response and sends a non-streaming request") {
    FakeOllama fake;
    OllamaClient client(config_for(fake));

    const auto output = client.generate("expand this");
    REQUIRE(output.has_value());
    CHECK(*output == "concurrency, threads");

    const auto request = crow::json::load(fake.last_body);
    REQUIRE(request);
    CHECK(std::string(request["model"].s()) == "test-model");
    CHECK(std::string(request["prompt"].s()) == "expand this");
    CHECK(request["stream"].b() == false);
}

TEST_CASE("generate asks for deterministic, bounded output") {
    FakeOllama fake;
    OllamaClient client(config_for(fake));

    REQUIRE(client.generate("expand this").has_value());

    const auto request = crow::json::load(fake.last_body);
    REQUIRE(request);
    REQUIRE(request.has("options"));
    CHECK(request["options"]["temperature"].d() == 0.0);
    CHECK(request["options"]["seed"].t() == crow::json::type::Number);
    CHECK(request["options"]["num_predict"].i() > 0);
    CHECK(request["options"]["num_predict"].i() <= 64);
}

TEST_CASE("generate fails on error statuses and malformed bodies") {
    FakeOllama fake;
    OllamaClient client(config_for(fake));

    fake.generate_status = 500;
    CHECK_FALSE(client.generate("x").has_value());

    fake.generate_status = 200;
    for (const char* body : {"not json", "[]", "{}", R"({"response":42})"}) {
        fake.generate_body = body;
        CHECK_FALSE(client.generate("x").has_value());
    }
}

TEST_CASE("generate fails when the service is unreachable") {
    int port = 0;
    {
        FakeOllama fake;
        port = fake.port;
    }
    OllamaConfig config;
    config.url = "http://127.0.0.1:" + std::to_string(port);
    config.timeout = std::chrono::milliseconds(200);
    OllamaClient client(config);

    CHECK_FALSE(client.generate("x").has_value());
    CHECK_FALSE(client.reachable());
}

TEST_CASE("generate gives up when the service is too slow") {
    FakeOllama fake;
    std::promise<void> release;
    fake.gate = release.get_future().share();
    OllamaClient client(config_for(fake));

    CHECK_FALSE(client.generate("x").has_value());
    release.set_value();
}

TEST_CASE("reachable reports a responding service") {
    FakeOllama fake;
    OllamaClient client(config_for(fake));

    CHECK(client.reachable());
}

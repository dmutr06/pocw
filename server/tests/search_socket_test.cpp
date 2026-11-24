#include "doctest/doctest.h"

#include <chrono>
#include <future>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "crow/crow_all.h"
#include "httplib/httplib.h"

#include "document_source.h"
#include "query_expander.h"
#include "search_service.h"
#include "search_socket.h"
#include "ws_pipeline.h"

namespace {

class OneDocument : public DocumentSource {
public:
    std::vector<std::string> list() const override { return {"a.txt"}; }
    std::string read(std::string_view) const override { return "parallel computing threads"; }
};

class GatedGenerator : public TextGenerator {
public:
    explicit GatedGenerator(std::shared_future<void> gate) : gate_(std::move(gate)) {}
    std::optional<std::string> generate(const std::string&) override {
        gate_.wait();
        return "threads, locks";
    }

private:
    std::shared_future<void> gate_;
};

struct Server {
    explicit Server(std::shared_future<void> gate)
        : generator(std::move(gate)),
          expander(generator, {std::chrono::seconds(10), 2, 5}),
          pipeline(service, expander),
          executor(2, 4),
          socket(pipeline, executor) {
        service.build(1);
        socket.attach(app);
        port = free_port();
        app.bindaddr("127.0.0.1").port(static_cast<std::uint16_t>(port)).multithreaded();
        running = app.run_async();
        app.wait_for_server_start();
    }

    ~Server() {
        app.stop();
        running.wait();
    }

    static int free_port() {
        httplib::Server probe;
        const int port = probe.bind_to_any_port("127.0.0.1");
        probe.stop();
        return port;
    }

    std::string url() const { return "ws://127.0.0.1:" + std::to_string(port) + "/ws/search"; }

    OneDocument source;
    SearchService service{source, 1};
    GatedGenerator generator;
    QueryExpander expander;
    SearchPipeline pipeline;
    ThreadPool executor;
    SearchSocket socket;
    crow::SimpleApp app;
    int port = 0;
    std::future<void> running;
};

std::shared_future<void> open_gate() {
    std::promise<void> gate;
    gate.set_value();
    return gate.get_future().share();
}

}  // namespace

TEST_CASE("the websocket route streams the pipeline stages and closes") {
    Server server(open_gate());

    httplib::ws::WebSocketClient client(server.url());
    client.set_read_timeout(std::chrono::seconds(5));
    REQUIRE(client.connect());
    REQUIRE(client.send(R"({"query":"parallel"})"));

    std::vector<std::string> stages;
    std::string message;
    while (client.read(message) == httplib::ws::Text) {
        const auto parsed = crow::json::load(message);
        REQUIRE(parsed);
        stages.push_back(std::string(parsed["stage"].s()));
    }

    CHECK(stages == std::vector<std::string>{"query_expansion", "keyword_search", "done"});
    CHECK_FALSE(client.is_open());
}

TEST_CASE("an invalid websocket request gets an error stage") {
    Server server(open_gate());

    httplib::ws::WebSocketClient client(server.url());
    client.set_read_timeout(std::chrono::seconds(5));
    REQUIRE(client.connect());
    REQUIRE(client.send("not json"));

    std::string message;
    REQUIRE(client.read(message) == httplib::ws::Text);
    const auto parsed = crow::json::load(message);
    CHECK(std::string(parsed["stage"].s()) == "error");
    CHECK(std::string(parsed["data"]["code"].s()) == "invalid_request");
    CHECK(client.read(message) != httplib::ws::Text);
}

TEST_CASE("a client that leaves mid-pipeline does not break the server") {
    std::promise<void> gate;
    Server server(gate.get_future().share());

    {
        httplib::ws::WebSocketClient client(server.url());
        REQUIRE(client.connect());
        REQUIRE(client.send(R"({"query":"parallel"})"));
        client.close();
    }
    gate.set_value();  // the abandoned pipeline now finishes against a closed socket

    httplib::ws::WebSocketClient second(server.url());
    second.set_read_timeout(std::chrono::seconds(5));
    REQUIRE(second.connect());
    REQUIRE(second.send(R"({"query":"parallel"})"));
    std::string message;
    int received = 0;
    while (second.read(message) == httplib::ws::Text) ++received;
    CHECK(received == 3);
}

TEST_CASE("oversized websocket messages are refused") {
    Server server(open_gate());

    httplib::ws::WebSocketClient client(server.url());
    client.set_read_timeout(std::chrono::seconds(5));
    REQUIRE(client.connect());
    client.send(std::string(2 * 1024 * 1024, 'x'));

    std::string message;
    CHECK(client.read(message) != httplib::ws::Text);
}

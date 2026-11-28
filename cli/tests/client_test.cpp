#include "doctest/doctest.h"

#include "client.h"
#include "httplib/httplib.h"

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <sstream>
#include <thread>

namespace {
class FakeServer {
public:
    explicit FakeServer(httplib::Server::Handler handler) {
        server.new_task_queue = [] { return new httplib::ThreadPool(1); };
        server.Post("/api/search", std::move(handler));
        const int port = server.bind_to_any_port("127.0.0.1");
        if (port < 0) throw std::runtime_error("cannot bind fake server");
        url = "http://127.0.0.1:" + std::to_string(port);
        worker = std::thread([this] { server.listen_after_bind(); });
        server.wait_until_ready();
    }
    ~FakeServer() {
        server.stop();
        worker.join();
    }
    std::string url;
    httplib::Server server;
    std::thread worker;
};

struct Invocation {
    std::ostringstream out, err;
    int run(const std::string& url, std::chrono::milliseconds timeout = std::chrono::seconds(5)) {
        return run_cli({"--server", url, "parallel \"computing\"\n"}, out, err, timeout);
    }
};
}  // namespace

TEST_CASE("invalid usage prints only stderr and returns usage status") {
    Invocation call;
    CHECK(run_cli({}, call.out, call.err) == 2);
    CHECK(call.out.str().empty());
    CHECK(call.err.str().find("usage:") != std::string::npos);
}

TEST_CASE("keyword request is json and ranked results retain server order") {
    std::string body, content_type;
    std::mutex captured;
    FakeServer server([&](const httplib::Request& request, httplib::Response& response) {
        std::lock_guard lock(captured);
        body = request.body;
        content_type = request.get_header_value("Content-Type");
        response.set_content(
            R"({"results":[{"doc_id":"b.txt","score":2.5,"snippet":"first match"},{"doc_id":"a.txt","score":1,"snippet":"second match"}],"time_ms":12.5})",
            "application/json");
    });
    Invocation call;
    CHECK(call.run(server.url) == 0);
    std::lock_guard lock(captured);
    CHECK(content_type == "application/json");
    CHECK(body.find(R"("mode":"keyword")") != std::string::npos);
    CHECK(body.find(R"(parallel \"computing\")") != std::string::npos);
    CHECK(call.err.str().empty());
    CHECK(call.out.str() ==
          "1. b.txt (score: 2.50)\n   first match\n2. a.txt (score: 1.00)\n   second match\n2 "
          "results in 13 ms\n");
}

TEST_CASE("empty results are successful and include timing") {
    FakeServer server([](const auto&, auto& response) {
        response.set_content(R"({"results":[],"time_ms":0})", "application/json");
    });
    Invocation call;
    CHECK(call.run(server.url) == 0);
    CHECK(call.err.str().empty());
    CHECK(call.out.str() == "No documents matched in 0.0 ms\n");
}

TEST_CASE("http failures report status and structured error without stdout") {
    for (int status : {400, 409, 500, 503}) {
        FakeServer server([status](const auto&, auto& response) {
            response.status = status;
            response.set_content(
                R"({"error":{"code":"index_unavailable","message":"Build the index before searching"}})",
                "application/json");
        });
        Invocation call;
        CHECK(call.run(server.url) == 1);
        CHECK(call.out.str().empty());
        CHECK(call.err.str().find(std::to_string(status)) != std::string::npos);
        CHECK(call.err.str().find("index_unavailable: Build the index before searching") !=
              std::string::npos);
    }
}

TEST_CASE("invalid responses fail without partial output or exceptions") {
    std::vector<std::string> bodies = {
        "",
        "not json",
        "null",
        "[]",
        "{}",
        R"({"results":[],"time_ms":0}garbage)",
        R"({"results":[],"time_ms":"1"})",
        R"({"results":[],"time_ms":-1})",
        R"({"results":[],"time_ms":1e999})",
        R"({"results":[],"time_ms":1.7976931348623157e308})",
        R"({"results":{},"time_ms":0})",
        R"({"results":[{}],"time_ms":0})",
        R"({"results":[{"doc_id":4,"score":1,"snippet":"x"}],"time_ms":0})",
        R"({"results":[{"doc_id":"a","score":"1","snippet":"x"}],"time_ms":0})",
        R"({"results":[{"doc_id":"a","score":1,"snippet":null}],"time_ms":0})",
        R"({"results":[{"doc_id":"a","score":1e999,"snippet":"x"}],"time_ms":0})",
        R"({"results":[{"doc_id":"a","score":1,"snippet":"ok"},{}],"time_ms":0})",
        std::string(1000, '[') + "0" + std::string(1000, ']'),
        std::string(1024 * 1024 + 1, 'x')};
    std::string too_many = R"({"time_ms":0,"results":[)";
    for (int i = 0; i < 21; ++i) {
        if (i) too_many += ',';
        too_many += R"({"doc_id":"a","score":1,"snippet":"x"})";
    }
    bodies.push_back(too_many + "]}");
    for (const auto& body : bodies) {
        FakeServer server(
            [&](const auto&, auto& response) { response.set_content(body, "application/json"); });
        Invocation call;
        CHECK(call.run(server.url) == 1);
        CHECK(call.out.str().empty());
        CHECK_FALSE(call.err.str().empty());
    }
}

TEST_CASE("malformed http errors and redirects do not echo arbitrary bodies") {
    for (int status : {302, 500, 503}) {
        FakeServer server([status](const auto&, auto& response) {
            response.status = status;
            response.set_header("Location", "http://127.0.0.1:1/");
            response.set_content("<html>private diagnostic</html>", "text/html");
        });
        Invocation call;
        CHECK(call.run(server.url) == 1);
        CHECK(call.out.str().empty());
        CHECK(call.err.str().find(std::to_string(status)) != std::string::npos);
        CHECK(call.err.str().find("private diagnostic") == std::string::npos);
    }
}

TEST_CASE("connection refused is a request failure") {
    httplib::Server unused;
    int port = unused.bind_to_any_port("127.0.0.1");
    REQUIRE(port > 0);
    unused.stop();
    Invocation call;
    CHECK(call.run("http://127.0.0.1:" + std::to_string(port)) == 1);
    CHECK(call.out.str().empty());
    CHECK_FALSE(call.err.str().empty());
}

TEST_CASE("a stalled response times out with bounded wait") {
    std::mutex mutex;
    std::condition_variable changed;
    bool release = false;
    FakeServer server([&](const auto&, auto& response) {
        std::unique_lock lock(mutex);
        changed.wait(lock, [&] { return release; });
        response.set_content(R"({"results":[],"time_ms":0})", "application/json");
    });
    Invocation call;
    const auto start = std::chrono::steady_clock::now();
    const int code = call.run(server.url, std::chrono::milliseconds(100));
    const auto elapsed = std::chrono::steady_clock::now() - start;
    {
        std::lock_guard lock(mutex);
        release = true;
    }
    changed.notify_all();
    CHECK(code == 1);
    CHECK(elapsed < std::chrono::seconds(2));
    CHECK(call.out.str().empty());
    CHECK_FALSE(call.err.str().empty());
}

TEST_CASE("periodic response bytes cannot evade the overall timeout") {
    std::mutex mutex;
    std::condition_variable changed;
    bool release = false;
    const std::string body = std::string(100, ' ') + R"({"results":[],"time_ms":0})";
    FakeServer server([&](const auto&, auto& response) {
        response.set_content_provider(
            body.size(), "application/json",
            [&](std::size_t offset, std::size_t length, httplib::DataSink& sink) {
                for (std::size_t i = offset; i < offset + length; ++i) {
                    if (!sink.write(body.data() + i, 1)) return false;
                    std::unique_lock lock(mutex);
                    if (changed.wait_for(lock, std::chrono::milliseconds(20),
                                         [&] { return release; }))
                        return false;
                }
                return true;
            });
    });
    Invocation call;
    const auto start = std::chrono::steady_clock::now();
    const int code = call.run(server.url, std::chrono::milliseconds(100));
    const auto elapsed = std::chrono::steady_clock::now() - start;
    {
        std::lock_guard lock(mutex);
        release = true;
    }
    changed.notify_all();
    CHECK(code == 1);
    CHECK(elapsed < std::chrono::seconds(1));
    CHECK(call.out.str().empty());
    CHECK_FALSE(call.err.str().empty());
}

TEST_CASE("server strings cannot inject terminal commands or output lines") {
    FakeServer server([](const auto&, auto& response) {
        response.set_content(
            R"({"results":[{"doc_id":"a\u001b[2J","score":1,"snippet":"line\nforged\tvalue"}],"time_ms":0})",
            "application/json");
    });
    Invocation call;
    CHECK(call.run(server.url) == 0);
    CHECK(call.out.str() ==
          "1. a\\x1b[2J (score: 1.00)\n   line\\x0aforged\\x09value\n1 result in 0.0 ms\n");
}

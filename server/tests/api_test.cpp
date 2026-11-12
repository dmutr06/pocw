#include "doctest/doctest.h"

#include <atomic>
#include <future>
#include <map>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "crow/crow_all.h"

#include "api.h"
#include "document_source.h"
#include "search_service.h"

namespace {

class FakeSource : public DocumentSource {
public:
    explicit FakeSource(std::map<std::string, std::string> documents)
        : documents_(std::move(documents)) {}

    std::vector<std::string> list() const override {
        std::vector<std::string> ids;
        for (const auto& entry : documents_) ids.push_back(entry.first);
        return ids;
    }

    std::string read(std::string_view id) const override {
        if (invalid_argument_.load()) throw std::invalid_argument("deep build bug");
        if (fail_.load()) throw std::runtime_error("read failed");
        const auto it = documents_.find(std::string(id));
        if (it == documents_.end()) throw std::runtime_error("missing document");
        return it->second;
    }

    void fail_reads(bool value) { fail_.store(value); }
    void fail_with_invalid_argument(bool value) { invalid_argument_.store(value); }

private:
    std::map<std::string, std::string> documents_;
    std::atomic<bool> fail_{false};
    std::atomic<bool> invalid_argument_{false};
};

class BlockingSource : public DocumentSource {
public:
    BlockingSource(std::shared_future<void> gate, std::promise<void> listed)
        : gate_(std::move(gate)), listed_(std::move(listed)) {}

    std::vector<std::string> list() const override {
        listed_.set_value();
        gate_.wait();
        return {"a.txt"};
    }

    std::string read(std::string_view) const override { return "alpha"; }

private:
    std::shared_future<void> gate_;
    mutable std::promise<void> listed_;
};

crow::json::rvalue parse(const HttpResponse& response) {
    auto value = crow::json::load(response.body);
    REQUIRE(value);
    return value;
}

std::string error_code(const HttpResponse& response) {
    const auto body = parse(response);
    return std::string(body["error"]["code"].s());
}

}

TEST_CASE("health reports status and ollama availability") {
    FakeSource source({});
    SearchService service(source, 2);
    Api api(service);

    const auto response = api.health();
    CHECK(response.status == 200);
    CHECK(response.content_type == "application/json");

    const auto body = parse(response);
    CHECK(std::string(body["status"].s()) == "ok");
    CHECK(body["ollama"].b() == false);
}

TEST_CASE("health reflects the ollama probe") {
    FakeSource source({});
    SearchService service(source, 2);
    bool available = true;
    Api api(service, [&] { return available; });

    CHECK(parse(api.health())["ollama"].b() == true);
    available = false;
    CHECK(parse(api.health())["ollama"].b() == false);
}

TEST_CASE("build returns the summary and updates stats") {
    FakeSource source({{"a.txt", "alpha"}});
    SearchService service(source, 2);
    Api api(service);

    const auto response = api.build(R"({"threads":2})");
    CHECK(response.status == 200);

    const auto body = parse(response);
    CHECK(std::string(body["status"].s()) == "ok");
    CHECK(body["documents_indexed"].i() == 1);
    CHECK(body["time_ms"].d() >= 0.0);

    const auto stats = parse(api.stats());
    CHECK(stats["documents"].i() == 1);
    CHECK(stats["threads_used"].i() == 2);
    CHECK(std::string(stats["index_state"].s()) == "ready");
}

TEST_CASE("build rejects invalid bodies and worker counts") {
    FakeSource source({{"a.txt", "alpha"}});
    SearchService service(source, 2);
    Api api(service);

    const std::vector<std::string> invalid = {
        "{",
        "[]",
        "{}",
        R"({"threads":0})",
        R"({"threads":-1})",
        R"({"threads":1.5})",
        R"({"threads":"2"})",
        R"({"threads":3})",
    };
    for (const auto& body : invalid) {
        const auto response = api.build(body);
        CHECK(response.status == 400);
        CHECK(error_code(response) == "invalid_request");
    }

    const auto too_large = api.build(std::string(1024 * 1024 + 1, 'x'));
    CHECK(too_large.status == 400);
    CHECK(error_code(too_large) == "invalid_request");
}

TEST_CASE("build reports an overlapping build") {
    std::promise<void> listed_promise;
    auto listed = listed_promise.get_future();
    std::promise<void> release_promise;
    auto gate = release_promise.get_future().share();
    BlockingSource source(gate, std::move(listed_promise));
    SearchService service(source, 2);
    Api api(service);

    std::thread builder([&service] { service.build(1); });
    listed.wait();

    const auto response = api.build(R"({"threads":1})");
    CHECK(response.status == 409);
    CHECK(error_code(response) == "build_in_progress");

    const auto search = api.search(R"({"query":"alpha","mode":"keyword"})");
    CHECK(search.status == 503);
    const auto search_body = parse(search);
    CHECK(std::string(search_body["error"]["code"].s()) == "index_unavailable");
    CHECK(std::string(search_body["error"]["message"].s()) == "Index build in progress");

    release_promise.set_value();
    builder.join();
}

TEST_CASE("build failures return an internal error") {
    FakeSource source({{"a.txt", "alpha"}});
    source.fail_reads(true);
    SearchService service(source, 2);
    Api api(service);

    const auto response = api.build(R"({"threads":1})");
    CHECK(response.status == 500);
    CHECK(error_code(response) == "build_failed");
    CHECK(service.stats().state == IndexState::failed);
}

TEST_CASE("deep build invalid argument errors return an internal error") {
    FakeSource source({{"a.txt", "alpha"}});
    source.fail_with_invalid_argument(true);
    SearchService service(source, 2);
    Api api(service);

    const auto response = api.build(R"({"threads":1})");
    CHECK(response.status == 500);
    CHECK(error_code(response) == "build_failed");
}

TEST_CASE("search returns ranked results and timing") {
    FakeSource source({{"a.txt", "parallel computing"}, {"b.txt", "other"}});
    SearchService service(source, 2);
    service.build(1);
    Api api(service);

    const auto response = api.search(R"({"query":"  parallel  ","mode":"keyword"})");
    CHECK(response.status == 200);

    const auto body = parse(response);
    const auto results = body["results"];
    REQUIRE(results.size() == 1);
    CHECK(std::string(results[0]["doc_id"].s()) == "a.txt");
    CHECK(results[0]["score"].d() > 0.0);
    CHECK(std::string(results[0]["snippet"].s()).find("parallel") != std::string::npos);
    CHECK(body["time_ms"].d() >= 0.0);
}

TEST_CASE("search rejects invalid bodies and queries") {
    FakeSource source({{"a.txt", "alpha"}});
    SearchService service(source, 2);
    Api api(service);

    const std::vector<std::string> invalid = {
        "{",
        "[]",
        "{}",
        R"({"query":"","mode":"keyword"})",
        R"({"query":"   ","mode":"keyword"})",
        R"({"query":"alpha"})",
        R"({"query":"alpha","mode":"expanded"})",
        "{\"query\":\"" + std::string(513, 'a') + "\",\"mode\":\"keyword\"}",
    };
    for (const auto& body : invalid) {
        const auto response = api.search(body);
        CHECK(response.status == 400);
        CHECK(error_code(response) == "invalid_request");
    }

    const auto too_large = api.search(std::string(1024 * 1024 + 1, 'x'));
    CHECK(too_large.status == 400);
    CHECK(error_code(too_large) == "invalid_request");
}

TEST_CASE("search accepts a query at the length limit") {
    FakeSource source({{"a.txt", "alpha"}});
    SearchService service(source, 2);
    Api api(service);

    const auto body =
        "{\"query\":\"" + std::string(512, 'a') + "\",\"mode\":\"keyword\"}";
    const auto response = api.search(body);
    CHECK(response.status == 503);
    CHECK(error_code(response) == "index_unavailable");
}

TEST_CASE("query limit counts characters, not bytes") {
    FakeSource source({{"a.txt", "alpha"}});
    SearchService service(source, 2);
    Api api(service);

    std::string at_limit;
    for (int i = 0; i < 512; ++i) at_limit += "é";
    const auto accepted =
        api.search("{\"query\":\"" + at_limit + "\",\"mode\":\"keyword\"}");
    CHECK(accepted.status == 503);

    std::string over_limit;
    for (int i = 0; i < 513; ++i) over_limit += "é";
    const auto rejected =
        api.search("{\"query\":\"" + over_limit + "\",\"mode\":\"keyword\"}");
    CHECK(rejected.status == 400);
    CHECK(error_code(rejected) == "invalid_request");
}

TEST_CASE("search reports an unavailable index") {
    FakeSource source({{"a.txt", "alpha"}});
    SearchService service(source, 2);
    Api api(service);

    const auto response = api.search(R"({"query":"alpha","mode":"keyword"})");
    CHECK(response.status == 503);
    CHECK(error_code(response) == "index_unavailable");
}

TEST_CASE("search failures during snippet reads return an internal error") {
    FakeSource source({{"a.txt", "alpha"}});
    SearchService service(source, 2);
    service.build(1);
    source.fail_reads(true);
    Api api(service);

    const auto response = api.search(R"({"query":"alpha","mode":"keyword"})");
    CHECK(response.status == 500);
    CHECK(error_code(response) == "internal_error");
}

TEST_CASE("routing and internal errors use the documented envelope") {
    FakeSource source({});
    SearchService service(source, 2);
    Api api(service);

    const auto not_found = api.route_error(404);
    CHECK(not_found.status == 404);
    CHECK(error_code(not_found) == "not_found");
    CHECK(not_found.content_type == "application/json");

    const auto method = api.route_error(405);
    CHECK(method.status == 405);
    CHECK(error_code(method) == "method_not_allowed");

    const auto internal = api.internal_error();
    CHECK(internal.status == 500);
    CHECK(error_code(internal) == "internal_error");
}

TEST_CASE("stats are zero before the first build") {
    FakeSource source({});
    SearchService service(source, 2);
    Api api(service);

    const auto response = api.stats();
    CHECK(response.status == 200);

    const auto body = parse(response);
    CHECK(body["documents"].i() == 0);
    CHECK(body["index_build_time_ms"].d() == 0.0);
    CHECK(body["threads_used"].i() == 0);
    CHECK(std::string(body["index_state"].s()) == "empty");
}

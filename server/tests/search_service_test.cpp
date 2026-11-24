#include "doctest/doctest.h"

#include <atomic>
#include <future>
#include <map>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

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
        if (fail_.load()) throw std::runtime_error("read failed");
        const auto it = documents_.find(std::string(id));
        if (it == documents_.end()) throw std::runtime_error("missing document");
        return it->second;
    }

    void fail_reads(bool value) { fail_.store(value); }

private:
    std::map<std::string, std::string> documents_;
    std::atomic<bool> fail_{false};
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

}  // namespace

TEST_CASE("build publishes the index and stats") {
    FakeSource source({{"a.txt", "alpha"}, {"b.txt", "beta"}});
    SearchService service(source, 4);

    const auto before = service.stats();
    CHECK(before.state == IndexState::empty);
    CHECK(before.documents == 0);
    CHECK(before.index_build_time_ms == 0.0);
    CHECK(before.threads_used == 0);

    const auto summary = service.build(2);
    CHECK(summary.documents_indexed == 2);
    CHECK(summary.time_ms >= 0.0);

    const auto after = service.stats();
    CHECK(after.state == IndexState::ready);
    CHECK(after.documents == 2);
    CHECK(after.threads_used == 2);
    CHECK(after.index_build_time_ms == doctest::Approx(summary.time_ms));

    const auto results = service.keyword_search("alpha", 20);
    REQUIRE(results.size() == 1);
    CHECK(results[0].document_id == "a.txt");
    CHECK(results[0].snippet.find("alpha") != std::string::npos);
}

TEST_CASE("rejects thread counts outside the configured limit") {
    FakeSource source({{"a.txt", "alpha"}});
    SearchService service(source, 2);

    CHECK_THROWS_AS(service.build(0), std::invalid_argument);
    CHECK_THROWS_AS(service.build(3), std::invalid_argument);
    CHECK(service.stats().state == IndexState::empty);
}

TEST_CASE("rejects overlapping builds and hides the index during a build") {
    std::promise<void> listed_promise;
    auto listed = listed_promise.get_future();
    std::promise<void> release_promise;
    auto gate = release_promise.get_future().share();
    BlockingSource source(gate, std::move(listed_promise));
    SearchService service(source, 4);

    std::promise<void> built_promise;
    auto built = built_promise.get_future();
    std::thread builder([&service, &built_promise] {
        service.build(1);
        built_promise.set_value();
    });

    listed.wait();
    CHECK(service.stats().state == IndexState::building);
    CHECK_THROWS_AS(service.build(1), BuildInProgress);
    try {
        service.keyword_search("alpha", 20);
        FAIL("expected IndexUnavailable");
    } catch (const IndexUnavailable& exception) {
        CHECK(std::string(exception.what()) == "Index build in progress");
    }

    release_promise.set_value();
    built.wait();
    builder.join();

    CHECK(service.stats().state == IndexState::ready);
    CHECK(service.keyword_search("alpha", 20).size() == 1);
}

TEST_CASE("a failed rebuild publishes nothing and keeps completed stats") {
    FakeSource source({{"a.txt", "alpha"}});
    SearchService service(source, 2);

    service.build(2);
    const auto completed = service.stats();

    source.fail_reads(true);
    CHECK_THROWS_AS(service.build(1), std::runtime_error);

    const auto failed = service.stats();
    CHECK(failed.state == IndexState::failed);
    CHECK(failed.documents == completed.documents);
    CHECK(failed.index_build_time_ms == completed.index_build_time_ms);
    CHECK(failed.threads_used == completed.threads_used);
    CHECK_THROWS_AS(service.keyword_search("alpha", 20), IndexUnavailable);

    source.fail_reads(false);
    CHECK(service.build(1).documents_indexed == 1);
    CHECK(service.stats().state == IndexState::ready);
}

TEST_CASE("a failed first build leaves empty stats") {
    FakeSource source({{"a.txt", "alpha"}});
    source.fail_reads(true);
    SearchService service(source, 2);

    CHECK_THROWS_AS(service.build(1), std::runtime_error);
    const auto stats = service.stats();
    CHECK(stats.state == IndexState::failed);
    CHECK(stats.documents == 0);
    CHECK(stats.index_build_time_ms == 0.0);
    CHECK(stats.threads_used == 0);
}

TEST_CASE("searches are unavailable before the first build") {
    FakeSource source({{"a.txt", "alpha"}});
    SearchService service(source, 2);

    CHECK_THROWS_AS(service.keyword_search("alpha", 20), IndexUnavailable);
}

TEST_CASE("ensure_available throws until an index is published") {
    FakeSource source({{"a.txt", "alpha"}});
    SearchService service(source, 2);

    CHECK_THROWS_AS(service.ensure_available(), IndexUnavailable);
    service.build(1);
    CHECK_NOTHROW(service.ensure_available());
}

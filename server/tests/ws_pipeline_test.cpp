#include "doctest/doctest.h"

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "crow/crow_all.h"

#include "document_source.h"
#include "query_expander.h"
#include "search_service.h"
#include "ws_pipeline.h"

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
        if (fail_reads) throw std::runtime_error("read failed");
        return documents_.at(std::string(id));
    }

    bool fail_reads = false;

private:
    std::map<std::string, std::string> documents_;
};

class FakeGenerator : public TextGenerator {
public:
    explicit FakeGenerator(std::optional<std::string> output) : output_(std::move(output)) {}

    std::optional<std::string> generate(const std::string&) override {
        ++calls;
        return output_;
    }

    int calls = 0;

private:
    std::optional<std::string> output_;
};

struct Fixture {
    explicit Fixture(std::optional<std::string> expansion)
        : generator(std::move(expansion)),
          expander(generator, {std::chrono::seconds(10), 2, 5}),
          pipeline(service, expander) {
        service.build(2);
    }

    FakeSource source{{{"a.txt", "parallel computing with threads"},
                       {"b.txt", "concurrency and locks"},
                       {"c.txt", "unrelated cooking recipes"}}};
    SearchService service{source, 2};
    FakeGenerator generator;
    QueryExpander expander;
    SearchPipeline pipeline;

    std::vector<crow::json::rvalue> messages;
    SearchPipeline::Outcome run(const std::string& request) {
        return pipeline.run(request, [this](const std::string& message) {
            auto parsed = crow::json::load(message);
            REQUIRE(parsed);
            messages.push_back(std::move(parsed));
            return true;
        });
    }

    std::string stage(std::size_t i) { return std::string(messages.at(i)["stage"].s()); }
};

}  // namespace

TEST_CASE("pipeline streams expansion, search and done in order") {
    Fixture f("concurrency, locks");

    CHECK(f.run(R"({"query":"parallel computing"})") == SearchPipeline::Outcome::done);

    REQUIRE(f.messages.size() == 3);
    CHECK(f.stage(0) == "query_expansion");
    CHECK(f.stage(1) == "keyword_search");
    CHECK(f.stage(2) == "done");
    CHECK_FALSE(f.messages[2].has("data"));

    const auto& expansion = f.messages[0]["data"];
    CHECK(std::string(expansion["original"].s()) == "parallel computing");
    REQUIRE(expansion["expanded_terms"].size() == 2);
    CHECK(std::string(expansion["expanded_terms"][0].s()) == "concurrency");
    CHECK_FALSE(expansion.has("fallback"));
    CHECK_FALSE(expansion.has("warning"));

    const auto& search = f.messages[1]["data"];
    CHECK(search["time_ms"].d() >= 0.0);
    REQUIRE(search["results"].size() == 2);
    // b.txt is found only through the expanded terms, which weigh less.
    CHECK(std::string(search["results"][0]["doc_id"].s()) == "a.txt");
    CHECK(std::string(search["results"][1]["doc_id"].s()) == "b.txt");
    CHECK(search["results"][1]["score"].d() < search["results"][0]["score"].d());
    CHECK(search["results"][0].has("score"));
    CHECK(search["results"][0].has("snippet"));
}

TEST_CASE("expansion fallback is reported and the original query is searched") {
    Fixture f(std::nullopt);

    CHECK(f.run(R"({"query":"parallel computing"})") == SearchPipeline::Outcome::done);

    REQUIRE(f.messages.size() == 3);
    const auto& expansion = f.messages[0]["data"];
    CHECK(expansion["expanded_terms"].size() == 0);
    CHECK(expansion["fallback"].b() == true);
    CHECK(std::string(expansion["warning"].s()) ==
          "Expansion unavailable; searching original keywords");

    const auto& search = f.messages[1]["data"];
    REQUIRE(search["results"].size() == 1);
    CHECK(std::string(search["results"][0]["doc_id"].s()) == "a.txt");
}

TEST_CASE("invalid requests send an error and no done") {
    Fixture f("extra");
    const std::string too_long = R"({"query":")" + std::string(513, 'a') + R"("})";

    for (const std::string& request : std::vector<std::string>{
             "not json", "[]", "{}", R"({"query":7})", R"({"query":"   "})", too_long}) {
        f.messages.clear();
        CHECK(f.run(request) == SearchPipeline::Outcome::error);

        REQUIRE(f.messages.size() == 1);
        CHECK(f.stage(0) == "error");
        CHECK(std::string(f.messages[0]["data"]["code"].s()) == "invalid_request");
        CHECK(f.messages[0]["data"]["message"].t() == crow::json::type::String);
    }
    CHECK(f.generator.calls == 0);
}

TEST_CASE("an unavailable index fails before expansion is requested") {
    FakeSource source({{"a.txt", "alpha"}});
    SearchService service(source, 2);
    FakeGenerator generator("extra");
    QueryExpander expander(generator, {});
    SearchPipeline pipeline(service, expander);

    std::vector<std::string> sent;
    const auto outcome = pipeline.run(R"({"query":"alpha"})", [&](const std::string& message) {
        sent.push_back(message);
        return true;
    });

    CHECK(outcome == SearchPipeline::Outcome::error);
    REQUIRE(sent.size() == 1);
    const auto message = crow::json::load(sent[0]);
    CHECK(std::string(message["stage"].s()) == "error");
    CHECK(std::string(message["data"]["code"].s()) == "index_unavailable");
    CHECK(std::string(message["data"]["message"].s()) == "Build the index before searching");
    CHECK(generator.calls == 0);
}

TEST_CASE("a search failure sends an internal error without done") {
    Fixture f("extra");
    f.source.fail_reads = true;

    CHECK(f.run(R"({"query":"parallel"})") == SearchPipeline::Outcome::error);

    REQUIRE(f.messages.size() == 2);
    CHECK(f.stage(0) == "query_expansion");
    CHECK(f.stage(1) == "error");
    CHECK(std::string(f.messages[1]["data"]["code"].s()) == "internal_error");
}

TEST_CASE("a disconnected client receives nothing further") {
    Fixture f("concurrency");

    int sent = 0;
    const auto outcome = f.pipeline.run(R"({"query":"parallel"})", [&](const std::string&) {
        ++sent;
        return false;
    });

    CHECK(outcome == SearchPipeline::Outcome::disconnected);
    CHECK(sent == 1);
}

TEST_CASE("stage_error builds the documented error message") {
    const auto message = crow::json::load(stage_error("server_busy", "Try again later"));
    REQUIRE(message);
    CHECK(std::string(message["stage"].s()) == "error");
    CHECK(std::string(message["data"]["code"].s()) == "server_busy");
    CHECK(std::string(message["data"]["message"].s()) == "Try again later");
}

#include "doctest/doctest.h"

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "index.h"

TEST_CASE("counts repeated terms and keeps document lengths") {
    const auto index = Index::build({{"a.txt", "the cat and the hat"}}, 1);

    REQUIRE(index.document_count() == 1);
    CHECK(index.document_id(0) == "a.txt");
    CHECK(index.document_length(0) == 5);
    CHECK(index.total_tokens() == 5);

    const auto& the = index.postings("the");
    REQUIRE(the.size() == 1);
    CHECK(the[0].document == 0);
    CHECK(the[0].frequency == 2);
    CHECK(index.document_frequency("the") == 1);

    const auto& cat = index.postings("cat");
    REQUIRE(cat.size() == 1);
    CHECK(cat[0].frequency == 1);

    CHECK(index.postings("missing").empty());
    CHECK(index.document_frequency("missing") == 0);
}

TEST_CASE("keeps stable document ids and sorts postings by document") {
    const auto index = Index::build(
        {{"b.txt", "shared beta"}, {"a.txt", "shared alpha"}, {"c.txt", "shared beta"}}, 2);

    REQUIRE(index.document_count() == 3);
    CHECK(index.document_id(0) == "b.txt");
    CHECK(index.document_id(1) == "a.txt");
    CHECK(index.document_id(2) == "c.txt");

    const auto& shared = index.postings("shared");
    REQUIRE(shared.size() == 3);
    CHECK(shared[0].document == 0);
    CHECK(shared[1].document == 1);
    CHECK(shared[2].document == 2);
    CHECK(index.document_frequency("shared") == 3);
}

TEST_CASE("handles empty document sets and empty documents") {
    const auto empty = Index::build({}, 1);
    CHECK(empty.document_count() == 0);
    CHECK(empty.total_tokens() == 0);
    CHECK(empty.terms().empty());
    CHECK(empty.postings("anything").empty());

    const auto blank = Index::build({{"blank.txt", " \t\n.,;!?"}}, 1);
    REQUIRE(blank.document_count() == 1);
    CHECK(blank.document_length(0) == 0);
    CHECK(blank.terms().empty());
}

namespace {

std::vector<Document> make_corpus() {
    std::vector<Document> documents;
    documents.reserve(200);
    for (int i = 0; i < 200; ++i) {
        std::string text;
        for (int j = 0; j < 60; ++j) {
            text += "term" + std::to_string((i * 7 + j * 5) % 50);
            text += (j % 4 == 0) ? ", " : " ";
        }
        documents.push_back({std::to_string(1000 + i) + ".txt", std::move(text)});
    }
    return documents;
}

}  // namespace

TEST_CASE("parallel build matches the single-worker reference") {
    const auto documents = make_corpus();
    const auto single = Index::build(documents, 1);
    const auto parallel = Index::build(documents, 8);

    REQUIRE(parallel.document_count() == documents.size());
    CHECK(parallel.document_count() == single.document_count());
    CHECK(parallel.total_tokens() == single.total_tokens());
    CHECK(parallel.terms() == single.terms());

    for (const auto& term : single.terms()) {
        CHECK(parallel.document_frequency(term) == single.document_frequency(term));
        CHECK(parallel.postings(term) == single.postings(term));
    }

    for (std::size_t i = 0; i < documents.size(); ++i) {
        CHECK(parallel.document_id(i) == documents[i].id);
        CHECK(parallel.document_length(i) == single.document_length(i));
    }
}

TEST_CASE("every worker count produces the single-worker index") {
    const auto documents = make_corpus();
    const auto single = Index::build(documents, 1);

    for (const std::size_t workers : {2u, 3u, 5u, 16u, 64u}) {
        CAPTURE(workers);
        const auto parallel = Index::build(documents, workers);
        REQUIRE(parallel.terms() == single.terms());
        CHECK(parallel.total_tokens() == single.total_tokens());
        for (const auto& term : single.terms()) {
            CHECK(parallel.postings(term) == single.postings(term));
        }
    }
}

TEST_CASE("rejects zero workers") {
    CHECK_THROWS_AS(Index::build({}, 0), std::invalid_argument);
}

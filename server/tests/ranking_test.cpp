#include "doctest/doctest.h"

#include <string>
#include <unordered_map>

#include "index.h"
#include "ranking.h"

namespace {

DocumentReader reader_for(const std::unordered_map<std::string, std::string>& documents) {
    return [&documents](std::string_view id) {
        const auto it = documents.find(std::string(id));
        return it == documents.end() ? std::string{} : it->second;
    };
}

bool is_utf8_continuation(unsigned char byte) {
    return (byte & 0xC0) == 0x80;
}

bool is_valid_utf8(std::string_view text) {
    for (std::size_t i = 0; i < text.size();) {
        const auto byte = static_cast<unsigned char>(text[i]);
        std::size_t length = 0;
        if (byte < 0x80) {
            length = 1;
        } else if ((byte & 0xE0) == 0xC0) {
            length = 2;
        } else if ((byte & 0xF0) == 0xE0) {
            length = 3;
        } else if ((byte & 0xF8) == 0xF0) {
            length = 4;
        } else {
            return false;
        }
        if (i + length > text.size()) return false;
        for (std::size_t offset = 1; offset < length; ++offset) {
            if (!is_utf8_continuation(static_cast<unsigned char>(text[i + offset]))) {
                return false;
            }
        }
        i += length;
    }
    return true;
}

}

TEST_CASE("ranks documents by term frequency") {
    const auto index = Index::build(
        {{"a.txt", "alpha alpha alpha"}, {"b.txt", "alpha"}, {"c.txt", "unrelated"}}, 1);
    const auto results = rank(index, "alpha", 20, [](std::string_view) { return std::string{}; });

    REQUIRE(results.size() == 2);
    CHECK(results[0].document_id == "a.txt");
    CHECK(results[1].document_id == "b.txt");
    CHECK(results[0].score > results[1].score);
}

TEST_CASE("uses document id as the deterministic tie-break") {
    const auto index =
        Index::build({{"b.txt", "same text"}, {"a.txt", "same text"}}, 2);
    const auto results = rank(index, "same", 20, [](std::string_view) { return std::string{}; });

    REQUIRE(results.size() == 2);
    CHECK(results[0].document_id == "a.txt");
    CHECK(results[1].document_id == "b.txt");
    CHECK(results[0].score == doctest::Approx(results[1].score));
}

TEST_CASE("matches documents containing any query term") {
    const auto index = Index::build(
        {{"a.txt", "alpha"}, {"b.txt", "beta"}, {"c.txt", "gamma"}}, 1);
    const auto results =
        rank(index, "alpha beta", 20, [](std::string_view) { return std::string{}; });

    REQUIRE(results.size() == 2);
    CHECK(results[0].document_id == "a.txt");
    CHECK(results[1].document_id == "b.txt");
}

TEST_CASE("deduplicates repeated query terms") {
    const auto index = Index::build({{"a.txt", "alpha"}, {"b.txt", "alpha beta"}}, 1);
    const auto once = rank(index, "alpha", 20, [](std::string_view) { return std::string{}; });
    const auto twice =
        rank(index, "alpha ALPHA", 20, [](std::string_view) { return std::string{}; });

    REQUIRE(once.size() == twice.size());
    for (std::size_t i = 0; i < once.size(); ++i) {
        CHECK(twice[i].document_id == once[i].document_id);
        CHECK(twice[i].score == doctest::Approx(once[i].score));
    }
}

TEST_CASE("applies the result limit after ranking") {
    const auto index = Index::build({{"5.txt", "x"},
                                     {"4.txt", "x"},
                                     {"3.txt", "x"},
                                     {"2.txt", "x"},
                                     {"1.txt", "x"}},
                                    3);
    const auto results = rank(index, "x", 2, [](std::string_view) { return std::string{}; });

    REQUIRE(results.size() == 2);
    CHECK(results[0].document_id == "1.txt");
    CHECK(results[1].document_id == "2.txt");
}

TEST_CASE("returns no results for an empty or termless query") {
    const auto index = Index::build({{"a.txt", "alpha"}}, 1);
    const auto reader = [](std::string_view) { return std::string{}; };

    CHECK(rank(index, "", 20, reader).empty());
    CHECK(rank(index, "  ,.;!? ", 20, reader).empty());
    CHECK(rank(index, "alpha", 0, reader).empty());
}

TEST_CASE("snippets show a bounded window around the first match") {
    std::unordered_map<std::string, std::string> documents;
    documents["a.txt"] = std::string(200, 'x') + "\n\nparallel COMPUTING " +
                         std::string(200, 'y');
    const auto index = Index::build({{"a.txt", documents["a.txt"]}}, 1);

    std::size_t reads = 0;
    const auto results = rank(index, "parallel", 20, [&](std::string_view id) {
        ++reads;
        return reader_for(documents)(id);
    });

    REQUIRE(results.size() == 1);
    CHECK(reads == 1);
    const auto& snippet = results[0].snippet;
    CHECK(snippet.find("parallel COMPUTING") != std::string::npos);
    CHECK(snippet.find('\n') == std::string::npos);
    CHECK(snippet.size() <= 166);
    CHECK(snippet.rfind("...", 0) == 0);
    CHECK(snippet.size() >= 3);
    CHECK(snippet.substr(snippet.size() - 3) == "...");
}

TEST_CASE("snippets keep multi-byte UTF-8 characters intact") {
    std::string prefix;
    for (int i = 0; i < 20; ++i) prefix += "é";
    for (int i = 0; i < 7; ++i) prefix += "€";

    std::string suffix;
    for (int i = 0; i < 200; ++i) suffix += "€";

    const std::string text = prefix + "parallel " + suffix;
    const auto index = Index::build({{"a.txt", text}}, 1);
    const auto results = rank(index, "parallel", 20, [&text](std::string_view) { return text; });

    REQUIRE(results.size() == 1);
    CHECK(results[0].snippet.find("parallel") != std::string::npos);
    CHECK(is_valid_utf8(results[0].snippet));
}

TEST_CASE("reads snippets only for returned results") {
    std::unordered_map<std::string, std::string> documents;
    documents["a.txt"] = "alpha";
    documents["b.txt"] = "alpha";
    const auto index =
        Index::build({{"a.txt", documents["a.txt"]}, {"b.txt", documents["b.txt"]}}, 1);

    std::size_t reads = 0;
    const auto results = rank(index, "alpha", 1, [&](std::string_view id) {
        ++reads;
        return reader_for(documents)(id);
    });

    REQUIRE(results.size() == 1);
    CHECK(reads == 1);
}

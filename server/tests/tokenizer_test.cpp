#include "doctest/doctest.h"

#include "tokenizer.h"

TEST_CASE("lowercases ASCII terms") {
    CHECK(tokenize("Hello WORLD") == std::vector<std::string>{"hello", "world"});
}

TEST_CASE("splits on every non-alphanumeric byte") {
    CHECK(tokenize("parallel-search,  computing!") ==
          std::vector<std::string>{"parallel", "search", "computing"});
    CHECK(tokenize("snake_case") == std::vector<std::string>{"snake", "case"});
}

TEST_CASE("keeps ASCII digits and drops other punctuation") {
    CHECK(tokenize("1001.txt") == std::vector<std::string>{"1001", "txt"});
    CHECK(tokenize("C++20 x86_64") == std::vector<std::string>{"c", "20", "x86", "64"});
}

TEST_CASE("empty input and separators produce no tokens") {
    CHECK(tokenize("").empty());
    CHECK(tokenize("  \t\n.,;!?--").empty());
}

TEST_CASE("non-ASCII bytes separate terms") {
    CHECK(tokenize("héllo") == std::vector<std::string>{"h", "llo"});
    CHECK(tokenize("café naïve") == std::vector<std::string>{"caf", "na", "ve"});
    CHECK(tokenize("東京").empty());
}

TEST_CASE("documents and queries use the same rules") {
    CHECK(tokenize("Parallel-Computing") == tokenize("parallel computing"));
    CHECK(tokenize("  SEARCH  ") == tokenize("search"));
}

TEST_CASE("in-place tokenizing yields the same terms as views into the text") {
    for (const std::string sample :
         {std::string("Hello WORLD"), std::string("C++20 x86_64, snake_case!"),
          std::string("caf\xc3\xa9 na\xc3\xafve"), std::string(""), std::string("  \t.,"),
          std::string("trailing word"), std::string("ALL CAPS END")}) {
        CAPTURE(sample);
        std::string buffer = sample;
        const auto views = tokenize_in_place(buffer);
        const std::vector<std::string> owned(views.begin(), views.end());
        CHECK(owned == tokenize(sample));
        for (const auto view : views) {
            CHECK(view.data() >= buffer.data());
            CHECK(view.data() + view.size() <= buffer.data() + buffer.size());
        }
    }
}

TEST_CASE("for_each_term visits the same terms in order") {
    const std::string sample = "Parallel-Computing, C++20 caf\xc3\xa9 END";
    std::string buffer = sample;
    std::vector<std::string> visited;
    const std::size_t count =
        for_each_term(buffer, [&visited](std::string_view term) { visited.emplace_back(term); });
    CHECK(visited == tokenize(sample));
    CHECK(count == visited.size());
}

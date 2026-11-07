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

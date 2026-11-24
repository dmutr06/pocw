#include "doctest/doctest.h"

#include "args.h"

TEST_CASE("query only uses the default server") {
    auto o = parse_args({"parallel computing"});
    REQUIRE(o.has_value());
    CHECK(o->query == "parallel computing");
    CHECK(o->server == "http://localhost:8080");
}

TEST_CASE("--server before the query overrides the server") {
    auto o = parse_args({"--server", "http://host:9000", "parallel computing"});
    REQUIRE(o.has_value());
    CHECK(o->server == "http://host:9000");
    CHECK(o->query == "parallel computing");
}

TEST_CASE("missing or empty query is rejected") {
    CHECK_FALSE(parse_args({}).has_value());
    CHECK_FALSE(parse_args({""}).has_value());
    CHECK_FALSE(parse_args({"--server", "http://host:9000"}).has_value());
}

TEST_CASE("flag without a value is rejected") {
    CHECK_FALSE(parse_args({"--server"}).has_value());
}

TEST_CASE("unknown flag is rejected") {
    CHECK_FALSE(parse_args({"--bogus", "x", "query"}).has_value());
    CHECK_FALSE(parse_args({"--bogus"}).has_value());
}

TEST_CASE("more than one positional argument is rejected") {
    CHECK_FALSE(parse_args({"one", "two"}).has_value());
}

TEST_CASE("option terminator permits hyphen-prefixed queries") {
    auto o = parse_args({"--", "-parallel computing"});
    REQUIRE(o);
    CHECK(o->query == "-parallel computing");
    CHECK(o->server == "http://localhost:8080");
    o = parse_args({"--server", "http://host:9000", "--", "--server"});
    REQUIRE(o);
    CHECK(o->query == "--server");
    CHECK(o->server == "http://host:9000");
    o = parse_args({"--", "--"});
    REQUIRE(o);
    CHECK(o->query == "--");
    CHECK(parse_args({"query", "--"}));
    CHECK_FALSE(parse_args({"--"}));
    CHECK_FALSE(parse_args({"--server", "--", "query"}));
    CHECK_FALSE(parse_args({"--", "query", "--server", "http://host"}));
    CHECK_FALSE(parse_args({"query", "--", "other"}));
}

TEST_CASE("help is an option only before the terminator") {
    for (const auto& args :
         std::vector<std::vector<std::string>>{{"--help"},
                                               {"-h"},
                                               {"--server", "http://host:9000", "--help"},
                                               {"--help", "--server", "http://host:9000"}}) {
        auto o = parse_args(args);
        REQUIRE(o);
        CHECK(o->help);
    }
    auto o = parse_args({"--", "--help"});
    REQUIRE(o);
    CHECK_FALSE(o->help);
    CHECK(o->query == "--help");
    CHECK_FALSE(parse_args({"--help", "--bogus"}));
}

TEST_CASE("queries are trimmed and limited by utf8 character count") {
    auto o = parse_args({" \tparallel computing\r\n"});
    REQUIRE(o.has_value());
    CHECK(o->query == "parallel computing");
    CHECK_FALSE(parse_args({" \t\n"}));
    CHECK(parse_args({std::string(512, 'a')}));
    CHECK_FALSE(parse_args({std::string(513, 'a')}));
    std::string unicode;
    for (int i = 0; i < 512; ++i) unicode += "é";
    CHECK(parse_args({unicode}));
    CHECK_FALSE(parse_args({unicode + "é"}));
}

TEST_CASE("server must be an http origin with an optional trailing slash") {
    for (const auto& url : {"", "https://host", "host:8080", "http://", "http://host/path",
                            "http://user@host", "http://host?x", "http://host#x", "http://host:0",
                            "http://host:65536", "http://host:no", "http://ho st"}) {
        CAPTURE(url);
        CHECK_FALSE(parse_args({"--server", url, "query"}));
    }
    auto o = parse_args({"query", "--server", "http://localhost:8080/"});
    REQUIRE(o);
    CHECK(o->server == "http://localhost:8080");
    CHECK(parse_args({"--server", "http://[::1]:8080", "query"}));
    CHECK_FALSE(parse_args({"--server", "http://host", "--server", "http://other", "query"}));
    CHECK_FALSE(parse_args({"-x"}));
}

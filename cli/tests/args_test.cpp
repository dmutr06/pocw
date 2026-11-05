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

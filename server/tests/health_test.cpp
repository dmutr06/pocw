#include "doctest/doctest.h"

#include "health.h"

TEST_CASE("health_json reports ollama available") {
    CHECK(health_json(true) == R"({"status":"ok","ollama":true})");
}

TEST_CASE("health_json reports ollama unavailable") {
    CHECK(health_json(false) == R"({"status":"ok","ollama":false})");
}

#include "doctest/doctest.h"

#include <map>
#include <string>
#include <vector>

#include "api.h"
#include "document_source.h"
#include "routes.h"
#include "search_service.h"

namespace {

class OneDocument : public DocumentSource {
public:
    std::vector<std::string> list() const override { return {"a.txt"}; }
    std::string read(std::string_view) const override { return "alpha beta"; }
};

struct Fixture {
    OneDocument source;
    SearchService service{source, 2};
    Api api{service};
    crow::SimpleApp app;

    Fixture() {
        register_routes(app, api);
        app.validate();
    }

    crow::response send(crow::HTTPMethod method, const std::string& url,
                        const std::string& body = "") {
        crow::request request;
        request.method = method;
        request.url = url;
        request.raw_url = url;
        request.body = body;
        crow::response response;
        app.handle_full(request, response);
        return response;
    }
};

std::string error_code(const crow::response& response) {
    const auto body = crow::json::load(response.body);
    REQUIRE(body);
    return std::string(body["error"]["code"].s());
}

}  // namespace

TEST_CASE("registered routes reach the api handlers") {
    Fixture fixture;

    CHECK(fixture.send(crow::HTTPMethod::Get, "/api/health").code == 200);
    CHECK(fixture.send(crow::HTTPMethod::Get, "/api/stats").code == 200);
    CHECK(fixture.send(crow::HTTPMethod::Post, "/api/index", R"({"threads":1})").code == 200);

    const auto search = fixture.send(crow::HTTPMethod::Post, "/api/search",
                                     R"({"query":"alpha","mode":"keyword"})");
    CHECK(search.code == 200);
}

TEST_CASE("unknown routes and wrong methods use the error envelope") {
    Fixture fixture;

    const auto missing = fixture.send(crow::HTTPMethod::Get, "/api/nope");
    CHECK(missing.code == 404);
    CHECK(error_code(missing) == "not_found");

    const auto wrong_method = fixture.send(crow::HTTPMethod::Get, "/api/search");
    CHECK(wrong_method.code == 405);
    CHECK(error_code(wrong_method) == "method_not_allowed");
}

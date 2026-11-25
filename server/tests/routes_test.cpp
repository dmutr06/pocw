#include "doctest/doctest.h"

#include <chrono>
#include <filesystem>
#include <fstream>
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

    explicit Fixture(const std::filesystem::path& web_root = {}) {
        register_routes(app, api, web_root);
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

TEST_CASE("production dashboard serves HTML and assets without exposing other files") {
    const auto root =
        std::filesystem::temp_directory_path() /
        ("pocw-web-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{root};
    std::filesystem::create_directories(root / "assets");
    std::ofstream(root / "index.html") << "<html>Search</html>";
    std::ofstream(root / "assets/app.js") << "console.log('search');";
    std::ofstream(root / "assets/app.css") << "body {}";
    std::ofstream(root / "secret.txt") << "private";
    std::filesystem::create_symlink(root / "secret.txt", root / "assets/link.txt");

    Fixture fixture(root);
    auto page = fixture.send(crow::HTTPMethod::Get, "/");
    CHECK(page.code == 200);
    CHECK(page.get_header_value("Content-Type") == "text/html");
    CHECK(fixture.send(crow::HTTPMethod::Get, "/assets/app.js").code == 200);
    auto css = fixture.send(crow::HTTPMethod::Get, "/assets/app.css");
    CHECK(css.code == 200);
    CHECK(css.get_header_value("Content-Type") == "text/css");
    for (const auto* path : {"/assets/missing.js", "/secret.txt", "/assets/../secret.txt",
                             "/assets/link.txt", "/api/missing"}) {
        CHECK(fixture.send(crow::HTTPMethod::Get, path).code == 404);
    }
    CHECK(fixture.send(crow::HTTPMethod::Get, "/api/health").code == 200);
}

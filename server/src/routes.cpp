#include "routes.h"

#include <exception>

namespace {

crow::response to_crow(const HttpResponse& source) {
    crow::response response(source.status, source.body);
    response.set_header("Content-Type", source.content_type);
    return response;
}

crow::response serve_file(Api& api, const std::filesystem::path& root, const std::string& name) {
    std::error_code error;
    const auto base = std::filesystem::canonical(root, error);
    if (error) return to_crow(api.route_error(404));
    const auto file = std::filesystem::canonical(base / name, error);
    if (error) return to_crow(api.route_error(404));
    const auto relative = file.lexically_relative(base);
    if (relative.empty() || *relative.begin() == ".." ||
        !std::filesystem::is_regular_file(file, error) || error) {
        return to_crow(api.route_error(404));
    }
    crow::response response;
    // The canonical path above is confined to the configured public directory.
    response.set_static_file_info_unsafe(file.string());
    return response;
}

}  // namespace

void register_routes(crow::SimpleApp& app, Api& api, const std::filesystem::path& web_root) {
    if (!web_root.empty()) {
        CROW_ROUTE(app, "/")([&api, web_root] { return serve_file(api, web_root, "index.html"); });
        CROW_ROUTE(app, "/assets/<path>")([&api, web_root](const std::string& path) {
            return serve_file(api, web_root / "assets", path);
        });
    }

    CROW_ROUTE(app, "/api/health")([&api] { return to_crow(api.health()); });

    CROW_ROUTE(app, "/api/index")
        .methods(crow::HTTPMethod::Post)(
            [&api](const crow::request& request) { return to_crow(api.build(request.body)); });

    CROW_ROUTE(app, "/api/search")
        .methods(crow::HTTPMethod::Post)(
            [&api](const crow::request& request) { return to_crow(api.search(request.body)); });

    CROW_ROUTE(app, "/api/stats")([&api] { return to_crow(api.stats()); });

    CROW_CATCHALL_ROUTE(app)([&api](const crow::request&, crow::response& response) {
        response = to_crow(api.route_error(response.code));
    });

    app.exception_handler([&api](crow::response& response) {
        try {
            throw;
        } catch (const std::exception& exception) {
            CROW_LOG_ERROR << "uncaught exception: " << exception.what();
        } catch (...) {
            CROW_LOG_ERROR << "uncaught unknown exception";
        }
        response = to_crow(api.internal_error());
    });
}

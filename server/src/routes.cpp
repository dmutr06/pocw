#include "routes.h"

#include <exception>

namespace {

crow::response to_crow(const HttpResponse& source) {
    crow::response response(source.status, source.body);
    response.set_header("Content-Type", source.content_type);
    return response;
}

}  // namespace

void register_routes(crow::SimpleApp& app, Api& api) {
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

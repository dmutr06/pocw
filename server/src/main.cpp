#include <cstdlib>
#include <filesystem>
#include <thread>

#include "crow/crow_all.h"

#include "api.h"
#include "directory_document_source.h"
#include "search_service.h"

namespace {

crow::response to_crow(const HttpResponse& source) {
    crow::response response(source.status, source.body);
    response.set_header("Content-Type", source.content_type);
    return response;
}

}

int main() {
    const char* port_env = std::getenv("PORT");
    const int port = port_env ? std::atoi(port_env) : 8080;

    const char* dataset_env = std::getenv("DATASET_DIR");
    const std::filesystem::path dataset = dataset_env ? dataset_env : "dataset";

    std::size_t max_workers = std::thread::hardware_concurrency();
    if (max_workers == 0) max_workers = 1;

    DirectoryDocumentSource documents(dataset);
    SearchService service(documents, max_workers);
    Api api(service);

    crow::SimpleApp app;

    CROW_ROUTE(app, "/api/health")([&api] { return to_crow(api.health()); });

    CROW_ROUTE(app, "/api/index")
        .methods(crow::HTTPMethod::Post)([&api](const crow::request& request) {
            return to_crow(api.build(request.body));
        });

    CROW_ROUTE(app, "/api/search")
        .methods(crow::HTTPMethod::Post)([&api](const crow::request& request) {
            return to_crow(api.search(request.body));
        });

    CROW_ROUTE(app, "/api/stats")([&api] { return to_crow(api.stats()); });

    app.bindaddr("0.0.0.0").port(static_cast<std::uint16_t>(port)).multithreaded().run();
}

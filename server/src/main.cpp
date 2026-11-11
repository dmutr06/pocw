#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>
#include <thread>

#include "crow/crow_all.h"

#include "api.h"
#include "directory_document_source.h"
#include "routes.h"
#include "search_service.h"

namespace {

int parse_port(const char* value) {
    if (!value) return 8080;

    const std::string text(value);
    int port = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), port);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() || port < 1 ||
        port > 65535) {
        std::fprintf(stderr, "invalid PORT value; using 8080\n");
        return 8080;
    }
    return port;
}

}

int main() {
    const int port = parse_port(std::getenv("PORT"));

    const char* host_env = std::getenv("HOST");
    const std::string host = host_env && *host_env ? host_env : "0.0.0.0";

    const char* dataset_env = std::getenv("DATASET_DIR");
    const std::filesystem::path dataset = dataset_env ? dataset_env : "dataset";

    std::size_t max_workers = std::thread::hardware_concurrency();
    if (max_workers == 0) max_workers = 1;

    DirectoryDocumentSource documents(dataset);
    SearchService service(documents, max_workers);
    Api api(service);

    crow::SimpleApp app;

    register_routes(app, api);

    app.bindaddr(host).port(static_cast<std::uint16_t>(port)).multithreaded().run();
}

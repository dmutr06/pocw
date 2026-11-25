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
#include "cached_probe.h"
#include "directory_document_source.h"
#include "ollama_client.h"
#include "query_expander.h"
#include "routes.h"
#include "search_service.h"
#include "search_socket.h"
#include "ws_pipeline.h"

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

}  // namespace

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
    OllamaConfig ollama_config;
    if (const char* url = std::getenv("OLLAMA_URL"); url && *url) ollama_config.url = url;
    if (const char* model = std::getenv("OLLAMA_MODEL"); model && *model) {
        ollama_config.model = model;
    }
    OllamaClient ollama(ollama_config);
    CachedProbe ollama_probe([&ollama] { return ollama.reachable(); }, std::chrono::seconds(5));

    QueryExpander expander(ollama, {});
    SearchPipeline pipeline(service, expander);
    ThreadPool search_executor(max_workers, 64);
    SearchSocket socket(pipeline, search_executor);

    Api api(service, [&ollama_probe] { return ollama_probe.get(); });

    crow::SimpleApp app;

    const char* web_env = std::getenv("WEB_DIR");
    register_routes(app, api, web_env ? web_env : "web/dist");
    socket.attach(app);

    app.bindaddr(host).port(static_cast<std::uint16_t>(port)).multithreaded().run();
}

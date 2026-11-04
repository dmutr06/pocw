#include <cstdlib>

#include "crow/crow_all.h"

#include "health.h"

int main() {
    const char* port_env = std::getenv("PORT");
    const int port = port_env ? std::atoi(port_env) : 8080;

    crow::SimpleApp app;

    CROW_ROUTE(app, "/api/health")([] {
        crow::response res(health_json(false));
        res.set_header("Content-Type", "application/json");
        return res;
    });

    app.bindaddr("0.0.0.0").port(static_cast<std::uint16_t>(port)).multithreaded().run();
}

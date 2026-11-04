#include "health.h"

std::string health_json(bool ollama_available) {
    return std::string(R"({"status":"ok","ollama":)") + (ollama_available ? "true" : "false") + "}";
}

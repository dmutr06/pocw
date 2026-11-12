#pragma once

#include <chrono>
#include <optional>
#include <string>

#include "query_expander.h"

struct OllamaConfig {
    std::string url = "http://localhost:11434";
    std::string model = "gemma3:1b";
    std::chrono::milliseconds timeout{8000};
};

// Minimal Ollama HTTP client. Every failure (connection, timeout, status,
// malformed body) is reported as "no result"; callers decide the fallback.
class OllamaClient : public TextGenerator {
public:
    explicit OllamaClient(OllamaConfig config);

    std::optional<std::string> generate(const std::string& prompt) override;

    // True when the service answers. Says nothing about the model.
    bool reachable() const;

private:
    OllamaConfig config_;
};

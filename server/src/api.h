#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "search_service.h"

struct HttpResponse {
    int status = 200;
    std::string body;
    std::string content_type = "application/json";
};

class Api {
public:
    // `ollama_available` backs the health response; it is called per request,
    // so it should be cheap (see CachedProbe).
    explicit Api(SearchService& service,
                 std::function<bool()> ollama_available = [] { return false; });

    HttpResponse health() const;
    HttpResponse build(std::string_view body);
    HttpResponse search(std::string_view body) const;
    HttpResponse stats() const;

    HttpResponse route_error(int status) const;
    HttpResponse internal_error() const;

private:
    SearchService& service_;
    std::function<bool()> ollama_available_;
};

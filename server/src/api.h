#pragma once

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
    explicit Api(SearchService& service);

    HttpResponse health() const;
    HttpResponse build(std::string_view body);
    HttpResponse search(std::string_view body) const;
    HttpResponse stats() const;

    HttpResponse route_error(int status) const;
    HttpResponse internal_error() const;

private:
    SearchService& service_;
};

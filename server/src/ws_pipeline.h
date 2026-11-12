#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "query_expander.h"
#include "search_service.h"

std::string stage_error(const std::string& code, const std::string& message);

// The staged expanded-search flow behind /ws/search, independent of the
// socket: validate, expand the query, search, report. Messages are handed to
// `send` in order; it returns false once the client is gone, and no further
// message is produced after that.
class SearchPipeline {
public:
    using Send = std::function<bool(const std::string&)>;

    enum class Outcome {
        done,
        error,
        disconnected,
    };

    SearchPipeline(SearchService& service, QueryExpander& expander);

    // `message` is the raw client text. Never throws.
    Outcome run(std::string_view message, const Send& send) const;

private:
    SearchService& service_;
    QueryExpander& expander_;
};

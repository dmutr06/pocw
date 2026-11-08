#pragma once

#include <string>
#include <string_view>
#include <vector>

class DocumentSource {
public:
    virtual ~DocumentSource() = default;

    virtual std::vector<std::string> list() const = 0;

    virtual std::string read(std::string_view id) const = 0;
};

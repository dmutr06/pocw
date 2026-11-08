#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "document_source.h"

class DirectoryDocumentSource : public DocumentSource {
public:
    explicit DirectoryDocumentSource(std::filesystem::path root);

    std::vector<std::string> list() const override;
    std::string read(std::string_view id) const override;

private:
    std::filesystem::path root_;
};

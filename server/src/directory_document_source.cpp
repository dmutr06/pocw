#include "directory_document_source.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <utility>

DirectoryDocumentSource::DirectoryDocumentSource(std::filesystem::path root)
    : root_(std::move(root).lexically_normal()) {}

std::vector<std::string> DirectoryDocumentSource::list() const {
    std::error_code error;
    if (!std::filesystem::is_directory(root_, error)) {
        throw std::runtime_error("dataset directory is not available");
    }

    std::vector<std::string> ids;
    try {
        for (const auto& entry : std::filesystem::recursive_directory_iterator(root_)) {
            if (!entry.is_regular_file() || entry.path().extension() != ".txt") continue;
            ids.push_back(entry.path().lexically_relative(root_).generic_string());
        }
    } catch (const std::filesystem::filesystem_error&) {
        throw std::runtime_error("dataset directory could not be read");
    }

    std::sort(ids.begin(), ids.end());
    return ids;
}

std::string DirectoryDocumentSource::read(std::string_view id) const {
    const auto path = root_ / std::filesystem::path(std::string(id));
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("document could not be read: " + std::string(id));
    }

    std::ostringstream contents;
    contents << input.rdbuf();
    if (input.bad()) {
        throw std::runtime_error("document could not be read: " + std::string(id));
    }
    return contents.str();
}

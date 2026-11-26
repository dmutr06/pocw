#include "directory_document_source.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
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
    const auto fail = [&id]() -> std::runtime_error {
        return std::runtime_error("document could not be read: " + std::string(id));
    };

    // Reads straight into a string sized from fstat: one copy from the page
    // cache, no stream buffering. Keeps reading past that size if the file grew.
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) throw fail();
    struct stat info{};
    if (::fstat(fd, &info) != 0) {
        ::close(fd);
        throw fail();
    }

    std::string contents(static_cast<std::size_t>(std::max<off_t>(info.st_size, 0)) + 1, '\0');
    std::size_t length = 0;
    for (;;) {
        if (length == contents.size()) contents.resize(contents.size() * 2);
        const ssize_t got = ::read(fd, contents.data() + length, contents.size() - length);
        if (got < 0) {
            if (errno == EINTR) continue;
            ::close(fd);
            throw fail();
        }
        if (got == 0) break;
        length += static_cast<std::size_t>(got);
    }
    ::close(fd);
    contents.resize(length);
    return contents;
}

#include "doctest/doctest.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>

#include "directory_document_source.h"

namespace {

class TempDirectory {
public:
    TempDirectory() {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path_ = std::filesystem::temp_directory_path() /
                ("pocw-document-source-" + std::to_string(stamp));
        std::filesystem::create_directories(path_);
    }

    ~TempDirectory() {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};

void write_file(const std::filesystem::path& path, std::string_view content) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream output(path, std::ios::binary);
    output.write(content.data(), static_cast<std::streamsize>(content.size()));
}

}  // namespace

TEST_CASE("lists .txt documents in stable path order") {
    TempDirectory directory;
    write_file(directory.path() / "b.txt", "beta");
    write_file(directory.path() / "a.txt", "alpha");
    write_file(directory.path() / "sub" / "c.txt", "gamma");
    write_file(directory.path() / "ignore.md", "ignored");

    DirectoryDocumentSource source(directory.path());
    CHECK(source.list() == std::vector<std::string>{"a.txt", "b.txt", "sub/c.txt"});
    CHECK(source.read("sub/c.txt") == "gamma");
}

TEST_CASE("reports a missing dataset directory") {
    TempDirectory directory;
    DirectoryDocumentSource source(directory.path() / "missing");
    CHECK_THROWS_AS(source.list(), std::runtime_error);
}

TEST_CASE("reports an unreadable document") {
    TempDirectory directory;
    write_file(directory.path() / "a.txt", "alpha");
    DirectoryDocumentSource source(directory.path());
    CHECK_THROWS_AS(source.read("missing.txt"), std::runtime_error);
}

TEST_CASE("reads exact bytes, including empty and large documents") {
    TempDirectory directory;
    const std::string binary("line\r\nwith\0nul\xff", 15);
    std::string large;
    for (int i = 0; i < 200000; ++i) large += static_cast<char>('a' + i % 26);
    write_file(directory.path() / "binary.txt", binary);
    write_file(directory.path() / "empty.txt", "");
    write_file(directory.path() / "large.txt", large);

    DirectoryDocumentSource source(directory.path());
    CHECK(source.read("binary.txt") == binary);
    CHECK(source.read("empty.txt").empty());
    CHECK(source.read("large.txt") == large);
}

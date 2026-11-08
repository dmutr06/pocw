#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

struct Document {
    std::string id;
    std::string text;
};

struct Posting {
    std::uint32_t document = 0;
    std::uint32_t frequency = 0;

    bool operator==(const Posting&) const = default;
};

// Immutable inverted index. Terms are split across independently locked
// shards while building; postings are sorted by document index afterwards.
class Index {
public:
    // Parallel build with the same observable result for any worker count.
    static Index build(const std::vector<Document>& documents, std::size_t workers);

    // Reads each document only while indexing it, so texts are not all held in
    // memory. Document IDs define enumeration order.
    static Index build(const std::vector<std::string>& document_ids,
                       const std::function<std::string(std::string_view)>& read_document,
                       std::size_t workers);

    std::size_t document_count() const noexcept;
    const std::string& document_id(std::size_t document) const;
    std::size_t document_length(std::size_t document) const;
    std::size_t total_tokens() const noexcept;

    const std::vector<Posting>& postings(std::string_view term) const;
    std::size_t document_frequency(std::string_view term) const;

    std::vector<std::string> terms() const;

private:
    Index() = default;

    static Index build_impl(const std::vector<std::string>& document_ids,
                            const std::function<std::string(std::size_t)>& load_text,
                            std::size_t workers);

    static constexpr std::size_t shard_count = 16;
    using PostingMap = std::unordered_map<std::string, std::vector<Posting>>;
    using Shards = std::array<PostingMap, shard_count>;

    std::vector<std::string> document_ids_;
    std::vector<std::uint32_t> document_lengths_;
    Shards shards_;
    std::size_t total_tokens_ = 0;
};

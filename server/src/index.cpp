#include "index.h"

#include <algorithm>
#include <functional>
#include <future>
#include <numeric>
#include <utility>

#include "concurrent_map.h"
#include "thread_pool.h"
#include "tokenizer.h"

namespace {

// A function object, not a function pointer, so std::sort can inline it.
constexpr auto by_document = [](const Posting& left, const Posting& right) {
    return left.document < right.document;
};

}  // namespace

Index Index::build(const std::vector<Document>& documents, std::size_t workers) {
    std::vector<std::string> document_ids;
    document_ids.reserve(documents.size());
    for (const auto& document : documents) {
        document_ids.push_back(document.id);
    }
    return build_impl(
        document_ids, [&documents](std::size_t document) { return documents[document].text; },
        workers);
}

Index Index::build(const std::vector<std::string>& document_ids,
                   const std::function<std::string(std::string_view)>& read_document,
                   std::size_t workers) {
    return build_impl(
        document_ids,
        [&document_ids, &read_document](std::size_t document) {
            return read_document(document_ids[document]);
        },
        workers);
}

Index Index::build_impl(const std::vector<std::string>& document_ids,
                        const std::function<std::string(std::size_t)>& load_text,
                        std::size_t workers) {
    Index index;
    index.document_ids_ = document_ids;
    index.document_lengths_.assign(document_ids.size(), 0);

    ConcurrentMap<std::vector<Posting>> postings(shard_count);
    const std::size_t queue_capacity = std::max<std::size_t>(1, workers * 4);
    ThreadPool pool(workers, queue_capacity);

    std::vector<std::future<void>> pending;
    pending.reserve(document_ids.size());
    for (std::size_t document = 0; document < document_ids.size(); ++document) {
        pending.push_back(pool.submit([&load_text, &postings, &index, document] {
            std::string text = load_text(document);
            // Terms are views into `text`, which outlives the counts and the batch.
            HashTable<std::uint32_t, std::string_view> counts;
            // Books in the corpus hold about one distinct term per 30-40 bytes;
            // sizing up front skips most of the table's doublings.
            counts.reserve(text.size() / 32);
            const std::size_t length =
                for_each_term(text, [&counts](std::string_view term) { ++counts[term]; });
            index.document_lengths_[document] = static_cast<std::uint32_t>(length);

            // One batch per document: each touched shard is locked once, and each
            // term reuses the hash computed for the local count.
            std::vector<HashedEntry<std::uint32_t>> entries;
            entries.reserve(counts.size());
            counts.for_each_hashed(
                [&entries](std::string_view term, std::uint64_t hash, std::uint32_t frequency) {
                    entries.push_back({term, hash, frequency});
                });
            const auto id = static_cast<std::uint32_t>(document);
            postings.upsert_batch<std::uint32_t>(
                std::span<const HashedEntry<std::uint32_t>>(entries),
                [id](std::vector<Posting>& list, const std::uint32_t& frequency) {
                    list.push_back(Posting{id, frequency});
                });
        }));
    }

    for (auto& future : pending) {
        future.get();
    }

    // Workers append out of document order; sort each shard's lists in parallel.
    index.shards_ = std::move(postings).into_shards();
    std::vector<std::future<void>> finalizing;
    finalizing.reserve(index.shards_.size());
    for (auto& shard : index.shards_) {
        finalizing.push_back(pool.submit([&shard] {
            shard.for_each([](const std::string&, std::vector<Posting>& list) {
                if (!std::is_sorted(list.begin(), list.end(), by_document)) {
                    std::sort(list.begin(), list.end(), by_document);
                }
            });
        }));
    }
    for (auto& future : finalizing) {
        future.get();
    }
    pool.shutdown();

    index.total_tokens_ = std::accumulate(index.document_lengths_.begin(),
                                          index.document_lengths_.end(), std::size_t{0});
    return index;
}

std::size_t Index::document_count() const noexcept {
    return document_ids_.size();
}

const std::string& Index::document_id(std::size_t document) const {
    return document_ids_[document];
}

std::size_t Index::document_length(std::size_t document) const {
    return document_lengths_[document];
}

std::size_t Index::total_tokens() const noexcept {
    return total_tokens_;
}

const std::vector<Posting>& Index::postings(std::string_view term) const {
    static const std::vector<Posting> none;
    if (shards_.empty()) return none;
    const std::uint64_t hash = hash_key(term);
    const auto* list = shards_[shard_for_hash(hash, shards_.size())].find(term, hash);
    return list ? *list : none;
}

std::size_t Index::document_frequency(std::string_view term) const {
    return postings(term).size();
}

std::vector<std::string> Index::terms() const {
    std::vector<std::string> result;
    for (const auto& shard : shards_) {
        result.reserve(result.size() + shard.size());
        shard.for_each([&result](const std::string& term, const std::vector<Posting>&) {
            result.push_back(term);
        });
    }
    std::sort(result.begin(), result.end());
    return result;
}

#include "index.h"

#include <algorithm>
#include <functional>
#include <future>
#include <mutex>
#include <numeric>
#include <utility>

#include "thread_pool.h"
#include "tokenizer.h"

namespace {

struct BuildShard {
    std::mutex mutex;
    std::unordered_map<std::string, std::vector<Posting>> postings;
};

std::size_t shard_for(std::string_view term, std::size_t shard_count) {
    return std::hash<std::string_view>{}(term) % shard_count;
}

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

    std::array<BuildShard, shard_count> shards;
    const std::size_t queue_capacity = std::max<std::size_t>(1, workers * 4);
    ThreadPool pool(workers, queue_capacity);

    std::vector<std::future<void>> pending;
    pending.reserve(document_ids.size());
    for (std::size_t document = 0; document < document_ids.size(); ++document) {
        pending.push_back(pool.submit([&load_text, &shards, &index, document] {
            const auto tokens = tokenize(load_text(document));
            index.document_lengths_[document] = static_cast<std::uint32_t>(tokens.size());

            std::unordered_map<std::string, std::uint32_t> counts;
            counts.reserve(tokens.size());
            for (const auto& token : tokens) {
                ++counts[token];
            }

            for (const auto& [term, frequency] : counts) {
                BuildShard& shard = shards[shard_for(term, shard_count)];
                const std::lock_guard<std::mutex> lock(shard.mutex);
                shard.postings[term].push_back(
                    Posting{static_cast<std::uint32_t>(document), frequency});
            }
        }));
    }

    for (auto& future : pending) {
        future.get();
    }
    pool.shutdown();

    for (std::size_t shard = 0; shard < shard_count; ++shard) {
        auto& postings = shards[shard].postings;
        for (auto& entry : postings) {
            auto& list = entry.second;
            std::sort(list.begin(), list.end(), [](const Posting& left, const Posting& right) {
                return left.document < right.document;
            });
        }
        index.shards_[shard] = std::move(postings);
    }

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
    const auto& shard = shards_[shard_for(term, shard_count)];
    const auto it = shard.find(std::string(term));
    return it == shard.end() ? none : it->second;
}

std::size_t Index::document_frequency(std::string_view term) const {
    return postings(term).size();
}

std::vector<std::string> Index::terms() const {
    std::vector<std::string> result;
    for (const auto& shard : shards_) {
        result.reserve(result.size() + shard.size());
        for (const auto& entry : shard) {
            result.push_back(entry.first);
        }
    }
    std::sort(result.begin(), result.end());
    return result;
}

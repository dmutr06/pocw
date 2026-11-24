#pragma once

#include <chrono>
#include <functional>
#include <mutex>

// Caches a boolean probe so frequent polling does not reach the probed
// service on every call. Concurrent callers wait for one probe instead of
// starting several.
class CachedProbe {
public:
    using Clock = std::function<std::chrono::steady_clock::time_point()>;

    CachedProbe(
        std::function<bool()> probe, std::chrono::milliseconds ttl,
        Clock clock = [] { return std::chrono::steady_clock::now(); });

    bool get();

private:
    std::function<bool()> probe_;
    std::chrono::milliseconds ttl_;
    Clock clock_;

    std::mutex mutex_;
    bool has_value_ = false;
    bool value_ = false;
    std::chrono::steady_clock::time_point checked_;
};

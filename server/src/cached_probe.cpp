#include "cached_probe.h"

#include <utility>

CachedProbe::CachedProbe(std::function<bool()> probe, std::chrono::milliseconds ttl, Clock clock)
    : probe_(std::move(probe)), ttl_(ttl), clock_(std::move(clock)) {}

bool CachedProbe::get() {
    std::lock_guard lock(mutex_);
    const auto now = clock_();
    if (!has_value_ || now - checked_ >= ttl_) {
        value_ = probe_();
        checked_ = now;
        has_value_ = true;
    }
    return value_;
}

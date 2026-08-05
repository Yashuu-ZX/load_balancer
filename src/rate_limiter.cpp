#include "rate_limiter.h"
#include "logger.h"

namespace gateway {

TokenBucket::TokenBucket(int capacity, int refill_rate)
    : capacity_(capacity), refill_rate_(refill_rate), tokens_(capacity) {
    last_refill_ = std::chrono::steady_clock::now();
}

bool TokenBucket::tryConsume(int tokens) {
    std::lock_guard<std::mutex> lock(mutex_);
    refill();
    
    if (tokens_ >= tokens) {
        tokens_ -= tokens;
        return true;
    }
    return false;
}

void TokenBucket::reset() {
    std::lock_guard<std::mutex> lock(mutex_);
    tokens_ = capacity_;
    last_refill_ = std::chrono::steady_clock::now();
}

void TokenBucket::refill() {
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        now - last_refill_).count() / 1000.0;
    
    double tokens_to_add = elapsed * refill_rate_;
    tokens_ = std::min(static_cast<double>(capacity_), tokens_ + tokens_to_add);
    last_refill_ = now;
}

RateLimiter::RateLimiter(const Config& config) : config_(config) {
}

bool RateLimiter::allowRequest(const std::string& client_id) {
    if (!config_.enabled) {
        return true;
    }
    
    std::lock_guard<std::mutex> lock(mutex_);
    
    // Get or create bucket for this client
    auto it = buckets_.find(client_id);
    if (it == buckets_.end()) {
        buckets_[client_id] = std::make_shared<TokenBucket>(
            config_.burst_size, config_.requests_per_second);
        it = buckets_.find(client_id);
    }
    
    bool allowed = it->second->tryConsume(1);
    
    if (!allowed) {
        LOG_WARN("Rate limit exceeded for client: " + client_id);
    }
    
    return allowed;
}

void RateLimiter::reset(const std::string& client_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = buckets_.find(client_id);
    if (it != buckets_.end()) {
        it->second->reset();
    }
}

void RateLimiter::cleanup() {
    std::lock_guard<std::mutex> lock(mutex_);
    // In production, you'd want to remove old buckets
    // For now, we keep them all
}

} // namespace gateway

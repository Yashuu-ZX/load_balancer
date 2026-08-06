#pragma once

#include <string>
#include <unordered_map>
#include <mutex>
#include <chrono>
#include <memory>

namespace gateway {

/**
 * Token Bucket implementation for rate limiting
 */
class TokenBucket {
public:
    TokenBucket(int capacity, int refill_rate);
    
    bool tryConsume(int tokens = 1);
    void reset();
    
private:
    void refill();
    
    int capacity_;
    int refill_rate_;
    double tokens_;
    std::chrono::steady_clock::time_point last_refill_;
    std::mutex mutex_;
};

/**
 * Rate Limiter - per-client rate limiting using token bucket
 */
class RateLimiter {
public:
    struct Config {
        bool enabled = true;
        int requests_per_second = 100;
        int burst_size = 150;
    };
    
    explicit RateLimiter(const Config& config);
    
    bool allowRequest(const std::string& client_id);
    void reset(const std::string& client_id);
    void cleanup();
    
private:
    Config config_;
    std::unordered_map<std::string, std::shared_ptr<TokenBucket>> buckets_;
    std::mutex mutex_;
};

} // namespace gateway

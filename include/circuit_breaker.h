#pragma once

#include <string>
#include <unordered_map>
#include <mutex>
#include <chrono>
#include <atomic>
#include <memory>

namespace gateway {

/**
 * Circuit Breaker states
 */
enum class CircuitState {
    CLOSED,      // Normal operation
    OPEN,        // Failing - reject requests
    HALF_OPEN    // Testing - allow limited requests
};

/**
 * Circuit Breaker - prevents cascading failures
 */
class CircuitBreaker {
public:
    struct Config {
        bool enabled = true;
        int failure_threshold = 5;
        int success_threshold = 2;
        int timeout_seconds = 30;
        int half_open_requests = 1;
    };
    
    explicit CircuitBreaker(const Config& config);
    
    bool allowRequest(const std::string& server_id);
    void recordSuccess(const std::string& server_id);
    void recordFailure(const std::string& server_id);
    
    CircuitState getState(const std::string& server_id) const;
    void reset(const std::string& server_id);
    
private:
    struct ServerCircuit {
        CircuitState state = CircuitState::CLOSED;
        int failure_count = 0;
        int success_count = 0;
        int half_open_attempts = 0;
        std::chrono::steady_clock::time_point open_time;
        mutable std::mutex mutex;
    };
    
    void transitionToOpen(ServerCircuit& circuit);
    void transitionToClosed(ServerCircuit& circuit);
    bool shouldAttemptReset(const ServerCircuit& circuit) const;
    
    Config config_;
    std::unordered_map<std::string, std::shared_ptr<ServerCircuit>> circuits_;
    mutable std::mutex mutex_;
};

} // namespace gateway

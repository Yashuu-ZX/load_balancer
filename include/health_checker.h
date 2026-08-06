#pragma once

#include "load_balancer.h"
#include <asio.hpp>
#include <memory>
#include <atomic>
#include <thread>
#include <map>
#include <chrono>

namespace gateway {

/**
 * Health Checker - monitors backend server health
 */
class HealthChecker {
public:
    struct Config {
        bool enabled = true;
        int interval_seconds = 5;
        int timeout_seconds = 2;
        int unhealthy_threshold = 3;
        int healthy_threshold = 2;
    };
    
    HealthChecker(std::shared_ptr<LoadBalancer> load_balancer, const Config& config);
    ~HealthChecker();
    
    void start();
    void stop();
    
private:
    void run();
    bool checkServerHealth(std::shared_ptr<BackendServer> server);
    
    std::shared_ptr<LoadBalancer> load_balancer_;
    Config config_;
    std::atomic<bool> running_{false};
    std::thread health_check_thread_;
    
    // Track consecutive failures/successes per server
    std::map<std::string, int> failure_counts_;
    std::map<std::string, int> success_counts_;
    std::mutex mutex_;
};

} // namespace gateway

#pragma once

#include "load_balancer.h"
#include "health_checker.h"
#include "rate_limiter.h"
#include "circuit_breaker.h"
#include "http_parser.h"
#include <boost/asio.hpp>
#include <memory>
#include <atomic>
#include <mutex>
#include <deque>
#include <chrono>

namespace gateway {

/**
 * Metrics tracking structure
 */
struct Metrics {
    std::atomic<uint64_t> total_requests{0};
    std::atomic<uint64_t> successful_requests{0};
    std::atomic<uint64_t> failed_requests{0};
    std::atomic<uint64_t> total_response_time_ms{0};
    
    std::mutex history_mutex;
    std::deque<double> request_rate_history;  // requests per second
    std::deque<double> response_time_history; // avg response time in ms
    std::chrono::steady_clock::time_point last_history_update;
    
    void recordRequest(bool success, uint64_t response_time_ms);
    void updateHistory();
    std::string toJson() const;
};

/**
 * Main API Gateway - coordinates all components
 */
class APIGateway {
public:
    struct Config {
        std::string host = "0.0.0.0";
        int port = 8080;
        int max_connections = 1000;
    };
    
    explicit APIGateway(const Config& config);
    ~APIGateway();
    
    void addBackendServer(const std::string& id, const std::string& host, int port, int weight = 1);
    
    void setHealthCheckConfig(const HealthChecker::Config& config);
    void setRateLimiterConfig(const RateLimiter::Config& config);
    void setCircuitBreakerConfig(const CircuitBreaker::Config& config);
    
    void start();
    void stop();
    
private:
    void acceptConnections();
    void handleClient(std::shared_ptr<boost::asio::ip::tcp::socket> client_socket);
    
    HttpResponse forwardRequest(const HttpRequest& request, std::shared_ptr<BackendServer> server);
    HttpResponse handleMetricsRequest();
    HttpResponse handleStaticFile(const std::string& path);
    bool isApiRequest(const std::string& path) const;
    
    Config config_;
    boost::asio::io_context io_context_;
    std::unique_ptr<boost::asio::ip::tcp::acceptor> acceptor_;
    
    std::shared_ptr<LoadBalancer> load_balancer_;
    std::unique_ptr<HealthChecker> health_checker_;
    std::unique_ptr<RateLimiter> rate_limiter_;
    std::unique_ptr<CircuitBreaker> circuit_breaker_;
    
    std::atomic<bool> running_{false};
    std::vector<std::thread> worker_threads_;
    
    Metrics metrics_;
    std::thread metrics_thread_;
};

} // namespace gateway

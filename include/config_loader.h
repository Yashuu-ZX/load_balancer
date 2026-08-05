#pragma once

#include "gateway.h"
#include "health_checker.h"
#include "rate_limiter.h"
#include "circuit_breaker.h"
#include <string>
#include <vector>

namespace gateway {

/**
 * Configuration loader from JSON file
 */
class ConfigLoader {
public:
    struct ServerConfig {
        std::string id;
        std::string host;
        int port;
        int weight;
    };
    
    struct GatewayConfiguration {
        APIGateway::Config gateway_config;
        std::vector<ServerConfig> backend_servers;
        HealthChecker::Config health_check_config;
        RateLimiter::Config rate_limiter_config;
        CircuitBreaker::Config circuit_breaker_config;
        std::string log_file;
        std::string log_level;
    };
    
    static GatewayConfiguration loadFromFile(const std::string& config_file);
    
private:
    static std::string trim(const std::string& str);
};

} // namespace gateway

#include "gateway.h"
#include "config_loader.h"
#include "logger.h"
#include <iostream>
#include <csignal>
#include <memory>

std::unique_ptr<gateway::APIGateway> g_gateway;

void signalHandler(int signal) {
    std::cout << "\nReceived signal " << signal << ", shutting down..." << std::endl;
    if (g_gateway) {
        g_gateway->stop();
    }
    exit(0);
}

int main(int argc, char* argv[]) {
    try {
        // Set up signal handlers
        std::signal(SIGINT, signalHandler);
        std::signal(SIGTERM, signalHandler);
        
        // Load configuration
        std::string config_file = "config/gateway_config.json";
        if (argc > 1) {
            config_file = argv[1];
        }
        
        std::cout << "Loading configuration from: " << config_file << std::endl;
        auto config = gateway::ConfigLoader::loadFromFile(config_file);
        
        // Initialize logger
        gateway::LogLevel log_level = gateway::LogLevel::INFO;
        if (config.log_level == "debug") log_level = gateway::LogLevel::DEBUG;
        else if (config.log_level == "warn") log_level = gateway::LogLevel::WARN;
        else if (config.log_level == "error") log_level = gateway::LogLevel::ERROR;
        
        gateway::Logger::getInstance().init(config.log_file, log_level);
        
        LOG_INFO("=== API Gateway Starting ===");
        LOG_INFO("Configuration loaded successfully");
        
        // Create gateway
        g_gateway = std::make_unique<gateway::APIGateway>(config.gateway_config);
        
        // Add backend servers
        for (const auto& server : config.backend_servers) {
            g_gateway->addBackendServer(server.id, server.host, server.port, server.weight);
        }
        
        // Configure components
        g_gateway->setHealthCheckConfig(config.health_check_config);
        g_gateway->setRateLimiterConfig(config.rate_limiter_config);
        g_gateway->setCircuitBreakerConfig(config.circuit_breaker_config);
        
        // Start gateway
        g_gateway->start();
        
        std::cout << "\n===========================================\n";
        std::cout << "   API Gateway is running\n";
        std::cout << "   Listening on " << config.gateway_config.host 
                  << ":" << config.gateway_config.port << "\n";
        std::cout << "   Backend servers: " << config.backend_servers.size() << "\n";
        std::cout << "   Press Ctrl+C to stop\n";
        std::cout << "===========================================\n\n";
        
        // Keep main thread alive
        while (true) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
        
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        LOG_ERROR("Fatal error: " + std::string(e.what()));
        return 1;
    }
    
    return 0;
}

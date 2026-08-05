#include "config_loader.h"
#include "logger.h"
#include <fstream>
#include <sstream>
#include <algorithm>

namespace gateway {

ConfigLoader::GatewayConfiguration ConfigLoader::loadFromFile(const std::string& config_file) {
    GatewayConfiguration config;
    
    std::ifstream file(config_file);
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open config file: " + config_file);
    }
    
    // Simple JSON-like parser (not a full JSON parser, just handles our config format)
    std::string line;
    std::string current_section;
    
    while (std::getline(file, line)) {
        line = trim(line);
        
        if (line.empty() || line[0] == '/' || line[0] == '#') {
            continue;
        }
        
        // Detect sections
        if (line.find("\"gateway\"") != std::string::npos) {
            current_section = "gateway";
        } else if (line.find("\"backend_servers\"") != std::string::npos) {
            current_section = "backend_servers";
        } else if (line.find("\"health_check\"") != std::string::npos) {
            current_section = "health_check";
        } else if (line.find("\"rate_limiter\"") != std::string::npos) {
            current_section = "rate_limiter";
        } else if (line.find("\"circuit_breaker\"") != std::string::npos) {
            current_section = "circuit_breaker";
        } else if (line.find("\"logging\"") != std::string::npos) {
            current_section = "logging";
        }
        
        // Parse key-value pairs
        if (line.find(":") != std::string::npos) {
            size_t colon = line.find(":");
            std::string key = line.substr(0, colon);
            std::string value = line.substr(colon + 1);
            
            // Clean up key and value
            key.erase(std::remove(key.begin(), key.end(), '\"'), key.end());
            key = trim(key);
            value.erase(std::remove(value.begin(), value.end(), '\"'), value.end());
            value.erase(std::remove(value.begin(), value.end(), ','), value.end());
            value = trim(value);
            
            // Parse based on current section
            if (current_section == "gateway") {
                if (key == "host") config.gateway_config.host = value;
                else if (key == "port") config.gateway_config.port = std::stoi(value);
                else if (key == "max_connections") config.gateway_config.max_connections = std::stoi(value);
            } else if (current_section == "health_check") {
                if (key == "enabled") config.health_check_config.enabled = (value == "true");
                else if (key == "interval_seconds") config.health_check_config.interval_seconds = std::stoi(value);
                else if (key == "timeout_seconds") config.health_check_config.timeout_seconds = std::stoi(value);
                else if (key == "unhealthy_threshold") config.health_check_config.unhealthy_threshold = std::stoi(value);
                else if (key == "healthy_threshold") config.health_check_config.healthy_threshold = std::stoi(value);
            } else if (current_section == "rate_limiter") {
                if (key == "enabled") config.rate_limiter_config.enabled = (value == "true");
                else if (key == "requests_per_second") config.rate_limiter_config.requests_per_second = std::stoi(value);
                else if (key == "burst_size") config.rate_limiter_config.burst_size = std::stoi(value);
            } else if (current_section == "circuit_breaker") {
                if (key == "enabled") config.circuit_breaker_config.enabled = (value == "true");
                else if (key == "failure_threshold") config.circuit_breaker_config.failure_threshold = std::stoi(value);
                else if (key == "success_threshold") config.circuit_breaker_config.success_threshold = std::stoi(value);
                else if (key == "timeout_seconds") config.circuit_breaker_config.timeout_seconds = std::stoi(value);
                else if (key == "half_open_requests") config.circuit_breaker_config.half_open_requests = std::stoi(value);
            } else if (current_section == "logging") {
                if (key == "level") config.log_level = value;
                else if (key == "file") config.log_file = value;
            }
        }
        
        // Parse backend server entries
        if (current_section == "backend_servers" && line.find("{") != std::string::npos) {
            ServerConfig server;
            while (std::getline(file, line)) {
                line = trim(line);
                if (line.find("}") != std::string::npos) break;
                
                if (line.find(":") != std::string::npos) {
                    size_t colon = line.find(":");
                    std::string key = line.substr(0, colon);
                    std::string value = line.substr(colon + 1);
                    
                    key.erase(std::remove(key.begin(), key.end(), '\"'), key.end());
                    key = trim(key);
                    value.erase(std::remove(value.begin(), value.end(), '\"'), value.end());
                    value.erase(std::remove(value.begin(), value.end(), ','), value.end());
                    value = trim(value);
                    
                    if (key == "id") server.id = value;
                    else if (key == "host") server.host = value;
                    else if (key == "port") server.port = std::stoi(value);
                    else if (key == "weight") server.weight = std::stoi(value);
                }
            }
            if (!server.id.empty()) {
                config.backend_servers.push_back(server);
            }
        }
    }
    
    return config;
}

std::string ConfigLoader::trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, last - first + 1);
}

} // namespace gateway

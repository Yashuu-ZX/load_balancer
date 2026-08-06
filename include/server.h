#pragma once

#include <string>
#include <memory>
#include <atomic>
#include <asio.hpp>

namespace gateway {

/**
 * Backend server representation
 */
struct BackendServer {
    std::string id;
    std::string host;
    int port;
    int weight;
    std::atomic<bool> healthy;
    std::atomic<int> active_connections;
    
    BackendServer(const std::string& id, const std::string& host, int port, int weight = 1)
        : id(id), host(host), port(port), weight(weight), healthy(true), active_connections(0) {}
    
    std::string address() const {
        return host + ":" + std::to_string(port);
    }
};

} // namespace gateway

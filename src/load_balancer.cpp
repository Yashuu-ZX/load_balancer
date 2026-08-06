#include "load_balancer.h"
#include "logger.h"
#include <algorithm>

namespace gateway {

LoadBalancer::LoadBalancer(LoadBalancingStrategy strategy) 
    : strategy_(strategy) {
}

void LoadBalancer::addServer(std::shared_ptr<BackendServer> server) {
    servers_.push_back(server);
    LOG_INFO("Added backend server: " + server->id + " (" + server->address() + ")");
}

std::shared_ptr<BackendServer> LoadBalancer::selectServer() {
    switch (strategy_.load()) {
        case LoadBalancingStrategy::ROUND_ROBIN:
            return selectRoundRobin();
        case LoadBalancingStrategy::LEAST_CONNECTIONS:
            return selectLeastConnections();
        case LoadBalancingStrategy::WEIGHTED_ROUND_ROBIN:
            return selectWeightedRoundRobin();
        default:
            return selectRoundRobin();
    }
}

void LoadBalancer::releaseServer(std::shared_ptr<BackendServer> server) {
    if (server) {
        server->active_connections.fetch_sub(1, std::memory_order_relaxed);
    }
}

std::vector<std::shared_ptr<BackendServer>> LoadBalancer::getServers() const {
    return servers_;
}

void LoadBalancer::setServerHealth(const std::string& server_id, bool healthy) {
    for (auto& server : servers_) {
        if (server->id == server_id) {
            server->healthy.store(healthy, std::memory_order_relaxed);
            break;
        }
    }
}

void LoadBalancer::setStrategy(LoadBalancingStrategy strategy) {
    strategy_.store(strategy, std::memory_order_relaxed);
    LOG_INFO("Load balancing strategy changed to: " + getStrategyString());
}

LoadBalancingStrategy LoadBalancer::getStrategy() const {
    return strategy_.load();
}

std::string LoadBalancer::getStrategyString() const {
    switch(strategy_.load()) {
        case LoadBalancingStrategy::ROUND_ROBIN: return "Round Robin";
        case LoadBalancingStrategy::LEAST_CONNECTIONS: return "Least Connections";
        case LoadBalancingStrategy::WEIGHTED_ROUND_ROBIN: return "Weighted";
        default: return "Unknown";
    }
}

std::shared_ptr<BackendServer> LoadBalancer::selectRoundRobin() {
    if (servers_.empty()) return nullptr;
    
    // We try to find a healthy server
    size_t attempts = 0;
    size_t num_servers = servers_.size();
    
    while (attempts < num_servers) {
        size_t index = current_index_.fetch_add(1, std::memory_order_relaxed) % num_servers;
        auto server = servers_[index];
        
        if (server->healthy.load(std::memory_order_relaxed)) {
            server->active_connections.fetch_add(1, std::memory_order_relaxed);
            return server;
        }
        attempts++;
    }
    
    return nullptr;
}

std::shared_ptr<BackendServer> LoadBalancer::selectLeastConnections() {
    if (servers_.empty()) return nullptr;
    
    std::shared_ptr<BackendServer> selected_server = nullptr;
    int min_connections = -1;
    
    for (const auto& server : servers_) {
        if (server->healthy.load(std::memory_order_relaxed)) {
            int active = server->active_connections.load(std::memory_order_relaxed);
            if (min_connections == -1 || active < min_connections) {
                min_connections = active;
                selected_server = server;
            }
        }
    }
    
    if (selected_server) {
        selected_server->active_connections.fetch_add(1, std::memory_order_relaxed);
    }
    
    return selected_server;
}

std::shared_ptr<BackendServer> LoadBalancer::selectWeightedRoundRobin() {
    if (servers_.empty()) return nullptr;
    
    size_t attempts = 0;
    size_t num_servers = servers_.size();
    
    while (attempts < num_servers) {
        size_t index = current_index_.fetch_add(1, std::memory_order_relaxed) % num_servers;
        auto server = servers_[index];
        
        if (server->healthy.load(std::memory_order_relaxed)) {
            // Very simplified weighted routing for lock-free
            if ((current_index_.load(std::memory_order_relaxed) % server->weight) == 0) {
                server->active_connections.fetch_add(1, std::memory_order_relaxed);
                return server;
            }
        }
        attempts++;
    }
    
    return selectRoundRobin();
}

} // namespace gateway

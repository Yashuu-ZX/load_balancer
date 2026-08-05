#include "load_balancer.h"
#include "logger.h"
#include <algorithm>

namespace gateway {

LoadBalancer::LoadBalancer(LoadBalancingStrategy strategy)
    : strategy_(strategy) {
}

void LoadBalancer::addServer(std::shared_ptr<BackendServer> server) {
    std::lock_guard<std::mutex> lock(mutex_);
    servers_.push_back(server);
    LOG_INFO("Added backend server: " + server->address());
}

void LoadBalancer::removeServer(const std::string& server_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    servers_.erase(
        std::remove_if(servers_.begin(), servers_.end(),
            [&server_id](const auto& server) {
                return server->id == server_id;
            }),
        servers_.end()
    );
    LOG_INFO("Removed backend server: " + server_id);
}

std::shared_ptr<BackendServer> LoadBalancer::selectServer() {
    switch (strategy_) {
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
        std::lock_guard<std::mutex> lock(mutex_);
        server->active_connections--;
    }
}

std::vector<std::shared_ptr<BackendServer>> LoadBalancer::getServers() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return servers_;
}

void LoadBalancer::setServerHealth(const std::string& server_id, bool healthy) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& server : servers_) {
        if (server->id == server_id) {
            server->healthy = healthy;
            LOG_INFO("Server " + server_id + " health status: " + 
                    (healthy ? "healthy" : "unhealthy"));
            break;
        }
    }
}

std::shared_ptr<BackendServer> LoadBalancer::selectRoundRobin() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (servers_.empty()) {
        return nullptr;
    }
    
    // Find healthy servers
    std::vector<std::shared_ptr<BackendServer>> healthy_servers;
    for (const auto& server : servers_) {
        if (server->healthy) {
            healthy_servers.push_back(server);
        }
    }
    
    if (healthy_servers.empty()) {
        return nullptr;
    }
    
    // Round-robin selection
    size_t index = current_index_.fetch_add(1) % healthy_servers.size();
    auto selected = healthy_servers[index];
    selected->active_connections++;
    
    return selected;
}

std::shared_ptr<BackendServer> LoadBalancer::selectLeastConnections() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (servers_.empty()) {
        return nullptr;
    }
    
    // Find server with least active connections
    std::shared_ptr<BackendServer> selected = nullptr;
    int min_connections = INT_MAX;
    
    for (const auto& server : servers_) {
        if (server->healthy && server->active_connections < min_connections) {
            min_connections = server->active_connections;
            selected = server;
        }
    }
    
    if (selected) {
        selected->active_connections++;
    }
    
    return selected;
}

std::shared_ptr<BackendServer> LoadBalancer::selectWeightedRoundRobin() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (servers_.empty()) {
        return nullptr;
    }
    
    // Build weighted list of healthy servers
    std::vector<std::shared_ptr<BackendServer>> weighted_servers;
    for (const auto& server : servers_) {
        if (server->healthy) {
            for (int i = 0; i < server->weight; i++) {
                weighted_servers.push_back(server);
            }
        }
    }
    
    if (weighted_servers.empty()) {
        return nullptr;
    }
    
    size_t index = current_index_.fetch_add(1) % weighted_servers.size();
    auto selected = weighted_servers[index];
    selected->active_connections++;
    
    return selected;
}

} // namespace gateway

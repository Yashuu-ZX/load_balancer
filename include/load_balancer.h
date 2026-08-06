#pragma once

#include "server.h"
#include <vector>
#include <memory>
#include <atomic>
#include <string>

namespace gateway {

/**
 * Load balancing strategies
 */
enum class LoadBalancingStrategy {
    ROUND_ROBIN,
    LEAST_CONNECTIONS,
    WEIGHTED_ROUND_ROBIN
};

/**
 * Load Balancer - selects backend server for incoming requests
 * Lock-free implementation
 */
class LoadBalancer {
public:
    explicit LoadBalancer(LoadBalancingStrategy strategy = LoadBalancingStrategy::ROUND_ROBIN);
    
    void addServer(std::shared_ptr<BackendServer> server);
    
    std::shared_ptr<BackendServer> selectServer();
    void releaseServer(std::shared_ptr<BackendServer> server);
    
    std::vector<std::shared_ptr<BackendServer>> getServers() const;
    void setServerHealth(const std::string& server_id, bool healthy);
    void setStrategy(LoadBalancingStrategy strategy);
    LoadBalancingStrategy getStrategy() const;
    std::string getStrategyString() const;
    
private:
    std::shared_ptr<BackendServer> selectRoundRobin();
    std::shared_ptr<BackendServer> selectLeastConnections();
    std::shared_ptr<BackendServer> selectWeightedRoundRobin();
    
    std::atomic<LoadBalancingStrategy> strategy_;
    std::vector<std::shared_ptr<BackendServer>> servers_;
    std::atomic<size_t> current_index_{0};
};

} // namespace gateway

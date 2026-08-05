#include "health_checker.h"
#include "logger.h"
#include <boost/asio.hpp>

namespace gateway {

HealthChecker::HealthChecker(std::shared_ptr<LoadBalancer> load_balancer, const Config& config)
    : load_balancer_(load_balancer), config_(config) {
}

HealthChecker::~HealthChecker() {
    stop();
}

void HealthChecker::start() {
    if (!config_.enabled || running_) {
        return;
    }
    
    running_ = true;
    health_check_thread_ = std::thread(&HealthChecker::run, this);
    LOG_INFO("Health checker started");
}

void HealthChecker::stop() {
    if (running_) {
        running_ = false;
        if (health_check_thread_.joinable()) {
            health_check_thread_.join();
        }
        LOG_INFO("Health checker stopped");
    }
}

void HealthChecker::run() {
    while (running_) {
        auto servers = load_balancer_->getServers();
        
        for (auto& server : servers) {
            bool is_healthy = checkServerHealth(server);
            
            std::lock_guard<std::mutex> lock(mutex_);
            
            if (is_healthy) {
                success_counts_[server->id]++;
                failure_counts_[server->id] = 0;
                
                if (!server->healthy && 
                    success_counts_[server->id] >= config_.healthy_threshold) {
                    load_balancer_->setServerHealth(server->id, true);
                    LOG_INFO("Server " + server->address() + " marked as healthy");
                }
            } else {
                failure_counts_[server->id]++;
                success_counts_[server->id] = 0;
                
                if (server->healthy && 
                    failure_counts_[server->id] >= config_.unhealthy_threshold) {
                    load_balancer_->setServerHealth(server->id, false);
                    LOG_WARN("Server " + server->address() + " marked as unhealthy");
                }
            }
        }
        
        std::this_thread::sleep_for(std::chrono::seconds(config_.interval_seconds));
    }
}

bool HealthChecker::checkServerHealth(std::shared_ptr<BackendServer> server) {
    try {
        boost::asio::io_context io_context;
        boost::asio::ip::tcp::socket socket(io_context);
        boost::asio::ip::tcp::resolver resolver(io_context);
        
        // Set timeout
        socket.open(boost::asio::ip::tcp::v4());
        
        // Try to connect
        auto endpoints = resolver.resolve(server->host, std::to_string(server->port));
        
        boost::system::error_code ec;
        boost::asio::connect(socket, endpoints, ec);
        
        if (ec) {
            LOG_DEBUG("Health check failed for " + server->address() + ": " + ec.message());
            return false;
        }
        
        // Send simple HTTP GET request
        std::string request = "GET /health HTTP/1.1\r\nHost: " + 
                            server->host + "\r\nConnection: close\r\n\r\n";
        boost::asio::write(socket, boost::asio::buffer(request), ec);
        
        if (ec) {
            socket.close();
            return false;
        }
        
        // Read response (just check if we get something back)
        boost::asio::streambuf response;
        boost::asio::read_until(socket, response, "\r\n", ec);
        
        socket.close();
        
        // If we got here without error, server is responding
        return !ec;
        
    } catch (const std::exception& e) {
        LOG_DEBUG("Health check exception for " + server->address() + ": " + e.what());
        return false;
    }
}

} // namespace gateway

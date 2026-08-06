#include "gateway.h"
#include "logger.h"
#include <iostream>
#include <sstream>
#include <fstream>
#include <memory>

namespace gateway {

// Metrics implementation
void Metrics::recordRequest(bool success, uint64_t response_time_ms) {
    total_requests.fetch_add(1, std::memory_order_relaxed);
    if (success) {
        successful_requests.fetch_add(1, std::memory_order_relaxed);
    } else {
        failed_requests.fetch_add(1, std::memory_order_relaxed);
    }
    total_response_time_ms.fetch_add(response_time_ms, std::memory_order_relaxed);
}

void Metrics::updateHistory() {
    std::lock_guard<std::mutex> lock(history_mutex);
    
    auto now = std::chrono::steady_clock::now();
    if (last_history_update == std::chrono::steady_clock::time_point{}) {
        last_history_update = now;
        return;
    }
    
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - last_history_update);
    if (elapsed.count() >= 1) {
        static uint64_t last_total = 0;
        uint64_t current_total = total_requests.load(std::memory_order_relaxed);
        double rps = (current_total - last_total) / static_cast<double>(elapsed.count());
        last_total = current_total;
        
        request_rate_history.push_back(rps);
        if (request_rate_history.size() > 60) request_rate_history.pop_front();
        
        double avg_time = current_total > 0 
            ? static_cast<double>(total_response_time_ms.load(std::memory_order_relaxed)) / current_total 
            : 0.0;
        response_time_history.push_back(avg_time);
        if (response_time_history.size() > 60) response_time_history.pop_front();
        
        last_history_update = now;
    }
}

std::string Metrics::toJson() const {
    std::ostringstream json;
    json << "{";
    json << "\"total_requests\":" << total_requests.load(std::memory_order_relaxed) << ",";
    json << "\"successful_requests\":" << successful_requests.load(std::memory_order_relaxed) << ",";
    json << "\"failed_requests\":" << failed_requests.load(std::memory_order_relaxed) << ",";
    
    uint64_t tr = total_requests.load(std::memory_order_relaxed);
    double avg_time = tr > 0 ? static_cast<double>(total_response_time_ms.load(std::memory_order_relaxed)) / tr : 0.0;
    json << "\"avg_response_time\":" << avg_time << ",";
    
    json << "\"request_rate_history\":[";
    {
        std::lock_guard<std::mutex> lock(const_cast<std::mutex&>(history_mutex));
        for (size_t i = 0; i < request_rate_history.size(); i++) {
            if (i > 0) json << ",";
            json << request_rate_history[i];
        }
    }
    json << "],";
    
    json << "\"response_time_history\":[";
    {
        std::lock_guard<std::mutex> lock(const_cast<std::mutex&>(history_mutex));
        for (size_t i = 0; i < response_time_history.size(); i++) {
            if (i > 0) json << ",";
            json << response_time_history[i];
        }
    }
    json << "]";
    json << "}";
    return json.str();
}


// Async Session Class
class Session : public std::enable_shared_from_this<Session> {
public:
    Session(asio::ip::tcp::socket socket, APIGateway* gateway)
        : client_socket_(std::move(socket)), 
          gateway_(gateway),
          backend_socket_(gateway->getIoContext()),
          resolver_(gateway->getIoContext()) {}

    void start() {
        start_time_ = std::chrono::steady_clock::now();
        doReadClient();
    }

private:
    void doReadClient() {
        auto self(shared_from_this());
        asio::async_read_until(client_socket_, client_buffer_, "\r\n\r\n",
            [this, self](asio::error_code ec, std::size_t bytes_transferred) {
                if (!ec) {
                    std::string request_str(
                        asio::buffers_begin(client_buffer_.data()),
                        asio::buffers_begin(client_buffer_.data()) + bytes_transferred
                    );
                    client_buffer_.consume(bytes_transferred);
                    
                    request_ = HttpRequest::parse(request_str);
                    
                    auto it = request_.headers.find("Content-Length");
                    if (it != request_.headers.end()) {
                        size_t cl = std::stoull(it->second);
                        if (cl > 0) {
                            size_t have_body = client_buffer_.size();
                            if (have_body < cl) {
                                asio::async_read(client_socket_, client_buffer_, asio::transfer_exactly(cl - have_body),
                                    [this, self](asio::error_code ec, std::size_t) {
                                        if (!ec) {
                                            std::string body_str(asio::buffers_begin(client_buffer_.data()), asio::buffers_begin(client_buffer_.data()) + client_buffer_.size());
                                            request_.body = body_str;
                                            client_buffer_.consume(client_buffer_.size());
                                            processClientRequest();
                                        }
                                    });
                                return;
                            } else {
                                std::string body_str(asio::buffers_begin(client_buffer_.data()), asio::buffers_begin(client_buffer_.data()) + cl);
                                request_.body = body_str;
                                client_buffer_.consume(cl);
                            }
                        }
                    }
                    processClientRequest();
                }
            });
    }

    void processClientRequest() {                    // Simple static files routing
                    if (request_.path == "/" || request_.path == "/index.html") {
                        sendResponse(handleStaticFile("frontend/index.html"));
                        return;
                    } else if (request_.path == "/style.css") {
                        sendResponse(handleStaticFile("frontend/style.css"));
                        return;
                    } else if (request_.path == "/app.js") {
                        sendResponse(handleStaticFile("frontend/app.js"));
                        return;
                    }
                    
                    // API endpoints
                    if (request_.path.find("/api/") == 0) {
                        if (request_.path == "/api/metrics") {
                            std::string metrics_json = gateway_->getMetrics()->toJson();
                            metrics_json.pop_back(); // remove trailing }
                            metrics_json += ",\"servers\":[";
                            auto servers = gateway_->getLoadBalancer()->getServers();
                            for (size_t i = 0; i < servers.size(); ++i) {
                                if (i > 0) metrics_json += ",";
                                metrics_json += "{\"id\":\"" + servers[i]->id + "\",\"healthy\":" + (servers[i]->healthy ? "true" : "false") + ",\"active_connections\":" + std::to_string(servers[i]->active_connections.load()) + "}";
                            }
                            metrics_json += "]}";
                            
                            HttpResponse res = HttpResponse::ok(metrics_json);
                            res.headers["Content-Type"] = "application/json";
                            res.headers["Access-Control-Allow-Origin"] = "*";
                            sendResponse(res);
                            return;
                        } 
                        else if (request_.path.find("/api/config/algorithm") == 0 && request_.method == "POST") {
                            std::string algo = request_.body;
                            if (algo == "ROUND_ROBIN") gateway_->getLoadBalancer()->setStrategy(LoadBalancingStrategy::ROUND_ROBIN);
                            else if (algo == "LEAST_CONNECTIONS") gateway_->getLoadBalancer()->setStrategy(LoadBalancingStrategy::LEAST_CONNECTIONS);
                            else if (algo == "WEIGHTED_ROUND_ROBIN") gateway_->getLoadBalancer()->setStrategy(LoadBalancingStrategy::WEIGHTED_ROUND_ROBIN);
                            
                            HttpResponse res = HttpResponse::ok("{\"status\":\"success\"}");
                            res.headers["Access-Control-Allow-Origin"] = "*";
                            sendResponse(res);
                            return;
                        }
                        else if (request_.path.find("/api/config/server") == 0 && request_.method == "POST") {
                            // extremely basic parsing for {"id":"1","healthy":false}
                            std::string id = "1";
                            bool healthy = true;
                            if (request_.body.find("\"id\":\"1\"") != std::string::npos) id = "1";
                            if (request_.body.find("\"id\":\"2\"") != std::string::npos) id = "2";
                            if (request_.body.find("\"id\":\"3\"") != std::string::npos) id = "3";
                            if (request_.body.find("\"id\":\"4\"") != std::string::npos) id = "4";
                            if (request_.body.find("false") != std::string::npos) healthy = false;
                            
                            gateway_->getLoadBalancer()->setServerHealth(id, healthy);
                            HttpResponse res = HttpResponse::ok("{\"status\":\"success\"}");
                            res.headers["Access-Control-Allow-Origin"] = "*";
                            sendResponse(res);
                            return;
                        }
                    }

                    // Reverse proxy logic
                    forwardToBackend();
    }

    void forwardToBackend() {
        if (gateway_->getRateLimiter() && !gateway_->getRateLimiter()->allowRequest(client_socket_.remote_endpoint().address().to_string())) {
            sendResponse(HttpResponse::tooManyRequests());
            return;
        }

        backend_server_ = gateway_->getLoadBalancer()->selectServer();
        if (!backend_server_) {
            sendResponse(HttpResponse::serviceUnavailable());
            return;
        }

        if (gateway_->getCircuitBreaker() && !gateway_->getCircuitBreaker()->allowRequest(backend_server_->id)) {
            gateway_->getLoadBalancer()->releaseServer(backend_server_);
            sendResponse(HttpResponse::serviceUnavailable());
            return;
        }

        auto self(shared_from_this());
        resolver_.async_resolve(backend_server_->host, std::to_string(backend_server_->port),
            [this, self](asio::error_code ec, asio::ip::tcp::resolver::results_type results) {
                if (!ec) {
                    asio::async_connect(backend_socket_, results,
                        [this, self](asio::error_code ec, asio::ip::tcp::endpoint) {
                            if (!ec) {
                                doWriteBackend();
                            } else {
                                handleBackendFailure();
                            }
                        });
                } else {
                    handleBackendFailure();
                }
            });
    }

    void doWriteBackend() {
        auto self(shared_from_this());
        request_string_ = request_.toString();
        asio::async_write(backend_socket_, asio::buffer(request_string_),
            [this, self](asio::error_code ec, std::size_t) {
                if (!ec) {
                    doReadBackend();
                } else {
                    handleBackendFailure();
                }
            });
    }

    void doReadBackend() {
        auto self(shared_from_this());
        asio::async_read_until(backend_socket_, backend_buffer_, "\r\n\r\n",
            [this, self](asio::error_code ec, std::size_t bytes_transferred) {
                if (!ec) {
                    std::string headers_str(
                        asio::buffers_begin(backend_buffer_.data()),
                        asio::buffers_begin(backend_buffer_.data()) + bytes_transferred
                    );
                    backend_buffer_.consume(bytes_transferred);
                    
                    size_t content_length = 0;
                    auto cl_pos = headers_str.find("Content-Length: ");
                    if (cl_pos == std::string::npos) cl_pos = headers_str.find("content-length: ");
                    if (cl_pos != std::string::npos) {
                        size_t end_pos = headers_str.find("\r\n", cl_pos);
                        if (end_pos != std::string::npos) {
                            content_length = std::stoull(headers_str.substr(cl_pos + 16, end_pos - cl_pos - 16));
                        }
                    }
                    
                    if (content_length > 0) {
                        size_t have_body = backend_buffer_.size();
                        if (have_body < content_length) {
                            asio::async_read(backend_socket_, backend_buffer_, asio::transfer_exactly(content_length - have_body),
                                [this, self, headers_str, content_length](asio::error_code ec, std::size_t) {
                                    if (!ec) {
                                        if (gateway_->getCircuitBreaker()) {
                                            gateway_->getCircuitBreaker()->recordSuccess(backend_server_->id);
                                        }
                                        std::string body_str(asio::buffers_begin(backend_buffer_.data()), asio::buffers_begin(backend_buffer_.data()) + backend_buffer_.size());
                                        backend_buffer_.consume(backend_buffer_.size());
                                        doWriteClient(headers_str + body_str);
                                    } else {
                                        handleBackendFailure();
                                    }
                                });
                            return;
                        } else {
                            if (gateway_->getCircuitBreaker()) {
                                gateway_->getCircuitBreaker()->recordSuccess(backend_server_->id);
                            }
                            std::string body_str(asio::buffers_begin(backend_buffer_.data()), asio::buffers_begin(backend_buffer_.data()) + content_length);
                            backend_buffer_.consume(content_length);
                            doWriteClient(headers_str + body_str);
                            return;
                        }
                    }
                    
                    if (gateway_->getCircuitBreaker()) {
                        gateway_->getCircuitBreaker()->recordSuccess(backend_server_->id);
                    }
                    
                    doWriteClient(headers_str);
                } else {
                    handleBackendFailure();
                }
            });
    }

    void handleBackendFailure() {
        if (gateway_->getCircuitBreaker()) {
            gateway_->getCircuitBreaker()->recordFailure(backend_server_->id);
        }
        gateway_->getLoadBalancer()->releaseServer(backend_server_);
        backend_server_ = nullptr;
        sendResponse(HttpResponse::serviceUnavailable());
    }

    void sendResponse(const HttpResponse& res) {
        response_string_ = res.toString();
        doWriteClient(response_string_);
    }

    void doWriteClient(const std::string& data) {
        auto self(shared_from_this());
        response_string_ = data;
        asio::async_write(client_socket_, asio::buffer(response_string_),
            [this, self](asio::error_code ec, std::size_t) {
                if (backend_server_) {
                    gateway_->getLoadBalancer()->releaseServer(backend_server_);
                }
                
                auto end_time = std::chrono::steady_clock::now();
                auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time_);
                gateway_->getMetrics()->recordRequest(true, duration.count());
            });
    }

    HttpResponse handleStaticFile(const std::string& path) {
        std::ifstream file(path, std::ios::binary);
        if (!file) return HttpResponse::error(404, "Not Found");
        
        std::ostringstream ss;
        ss << file.rdbuf();
        HttpResponse res = HttpResponse::ok(ss.str());
        
        if (path.find(".html") != std::string::npos) res.headers["Content-Type"] = "text/html";
        else if (path.find(".css") != std::string::npos) res.headers["Content-Type"] = "text/css";
        else if (path.find(".js") != std::string::npos) res.headers["Content-Type"] = "application/javascript";
        
        return res;
    }

    asio::ip::tcp::socket client_socket_;
    asio::ip::tcp::socket backend_socket_;
    asio::ip::tcp::resolver resolver_;
    asio::streambuf client_buffer_;
    asio::streambuf backend_buffer_;
    
    APIGateway* gateway_;
    HttpRequest request_;
    std::shared_ptr<BackendServer> backend_server_;
    std::string request_string_;
    std::string response_string_;
    std::chrono::steady_clock::time_point start_time_;
};

// APIGateway Implementation
APIGateway::APIGateway(const Config& config) : config_(config) {
    load_balancer_ = std::make_shared<LoadBalancer>(LoadBalancingStrategy::ROUND_ROBIN);
}

APIGateway::~APIGateway() {
    stop();
}

void APIGateway::addBackendServer(const std::string& id, const std::string& host, 
                                  int port, int weight) {
    auto server = std::make_shared<BackendServer>(id, host, port, weight);
    load_balancer_->addServer(server);
}

void APIGateway::setHealthCheckConfig(const HealthChecker::Config& config) {
    health_checker_ = std::make_unique<HealthChecker>(load_balancer_, config);
}

void APIGateway::setRateLimiterConfig(const RateLimiter::Config& config) {
    rate_limiter_ = std::make_unique<RateLimiter>(config);
}

void APIGateway::setCircuitBreakerConfig(const CircuitBreaker::Config& config) {
    circuit_breaker_ = std::make_unique<CircuitBreaker>(config);
}

void APIGateway::start() {
    try {
        running_ = true;
        
        asio::ip::tcp::endpoint endpoint(
            asio::ip::address::from_string(config_.host), 
            config_.port
        );
        acceptor_ = std::make_unique<asio::ip::tcp::acceptor>(
            io_context_, endpoint
        );
        
        LOG_INFO("API Gateway starting on " + config_.host + ":" + 
                std::to_string(config_.port) + " with pure Async I/O Event Loop");
        
        if (health_checker_) health_checker_->start();
        
        metrics_thread_ = std::thread([this]() {
            while (running_) {
                metrics_.updateHistory();
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
        });
        
        acceptConnections();
        
        // Run IO context in multiple worker threads (thread pool for event loop)
        int thread_count = std::thread::hardware_concurrency();
        for (int i = 0; i < thread_count; i++) {
            worker_threads_.emplace_back([this]() {
                io_context_.run();
            });
        }
        
    } catch (const std::exception& e) {
        LOG_ERROR("Failed to start API Gateway: " + std::string(e.what()));
        throw;
    }
}

void APIGateway::stop() {
    if (!running_) return;
    running_ = false;
    LOG_INFO("Stopping API Gateway...");
    
    if (health_checker_) health_checker_->stop();
    if (metrics_thread_.joinable()) metrics_thread_.join();
    if (acceptor_) acceptor_->close();
    io_context_.stop();
    
    for (auto& thread : worker_threads_) {
        if (thread.joinable()) thread.join();
    }
    LOG_INFO("API Gateway stopped");
}

void APIGateway::acceptConnections() {
    auto socket = std::make_shared<asio::ip::tcp::socket>(io_context_);
    
    acceptor_->async_accept(*socket, [this, socket](asio::error_code ec) {
        if (!ec && running_) {
            // Spawn async session!
            std::make_shared<Session>(std::move(*socket), this)->start();
        }
        if (running_) {
            acceptConnections();
        }
    });
}

} // namespace gateway

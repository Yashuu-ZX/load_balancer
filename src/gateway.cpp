#include "gateway.h"
#include "logger.h"
#include <iostream>
#include <sstream>
#include <fstream>

namespace gateway {

// Metrics implementation
void Metrics::recordRequest(bool success, uint64_t response_time_ms) {
    total_requests++;
    if (success) {
        successful_requests++;
    } else {
        failed_requests++;
    }
    total_response_time_ms += response_time_ms;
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
        // Calculate requests per second
        static uint64_t last_total = 0;
        uint64_t current_total = total_requests;
        double rps = (current_total - last_total) / static_cast<double>(elapsed.count());
        last_total = current_total;
        
        request_rate_history.push_back(rps);
        if (request_rate_history.size() > 60) {
            request_rate_history.pop_front();
        }
        
        // Calculate average response time
        double avg_time = total_requests > 0 
            ? static_cast<double>(total_response_time_ms) / total_requests 
            : 0.0;
        response_time_history.push_back(avg_time);
        if (response_time_history.size() > 60) {
            response_time_history.pop_front();
        }
        
        last_history_update = now;
    }
}

std::string Metrics::toJson() const {
    std::ostringstream json;
    json << "{";
    json << "\"total_requests\":" << total_requests << ",";
    json << "\"successful_requests\":" << successful_requests << ",";
    json << "\"failed_requests\":" << failed_requests << ",";
    
    double avg_time = total_requests > 0 
        ? static_cast<double>(total_response_time_ms) / total_requests 
        : 0.0;
    json << "\"avg_response_time\":" << avg_time << ",";
    
    // Add history data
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
        
        // Create acceptor
        boost::asio::ip::tcp::endpoint endpoint(
            boost::asio::ip::address::from_string(config_.host), 
            config_.port
        );
        acceptor_ = std::make_unique<boost::asio::ip::tcp::acceptor>(
            io_context_, endpoint
        );
        
        LOG_INFO("API Gateway starting on " + config_.host + ":" + 
                std::to_string(config_.port));
        
        // Start health checker
        if (health_checker_) {
            health_checker_->start();
        }
        
        // Start metrics updater thread
        metrics_thread_ = std::thread([this]() {
            while (running_) {
                metrics_.updateHistory();
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
        });
        
        // Start accepting connections
        acceptConnections();
        
        // Run IO context in worker threads
        int thread_count = std::thread::hardware_concurrency();
        for (int i = 0; i < thread_count; i++) {
            worker_threads_.emplace_back([this]() {
                io_context_.run();
            });
        }
        
        LOG_INFO("API Gateway started with " + std::to_string(thread_count) + " worker threads");
        
    } catch (const std::exception& e) {
        LOG_ERROR("Failed to start API Gateway: " + std::string(e.what()));
        throw;
    }
}

void APIGateway::stop() {
    if (!running_) {
        return;
    }
    
    running_ = false;
    
    LOG_INFO("Stopping API Gateway...");
    
    // Stop health checker
    if (health_checker_) {
        health_checker_->stop();
    }
    
    // Stop metrics thread
    if (metrics_thread_.joinable()) {
        metrics_thread_.join();
    }
    
    // Stop accepting new connections
    if (acceptor_) {
        acceptor_->close();
    }
    
    // Stop IO context
    io_context_.stop();
    
    // Wait for worker threads
    for (auto& thread : worker_threads_) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    
    LOG_INFO("API Gateway stopped");
}

void APIGateway::acceptConnections() {
    auto socket = std::make_shared<boost::asio::ip::tcp::socket>(io_context_);
    
    acceptor_->async_accept(*socket, [this, socket](boost::system::error_code ec) {
        if (!ec && running_) {
            // Handle client in separate thread
            std::thread(&APIGateway::handleClient, this, socket).detach();
        }
        
        // Accept next connection
        if (running_) {
            acceptConnections();
        }
    });
}

void APIGateway::handleClient(std::shared_ptr<boost::asio::ip::tcp::socket> client_socket) {
    try {
        auto start_time = std::chrono::steady_clock::now();
        
        // Read client request
        boost::asio::streambuf buffer;
        boost::asio::read_until(*client_socket, buffer, "\r\n\r\n");
        
        std::string request_str(
            boost::asio::buffers_begin(buffer.data()),
            boost::asio::buffers_begin(buffer.data()) + buffer.size()
        );
        
        HttpRequest request = HttpRequest::parse(request_str);
        std::string client_id = client_socket->remote_endpoint().address().to_string();
        
        LOG_INFO("Request: " + request.method + " " + request.path + " from " + client_id);
        
        // Check if this is an API request
        if (isApiRequest(request.path)) {
            HttpResponse response;
            
            if (request.path == "/api/metrics") {
                response = handleMetricsRequest();
            } else if (request.path == "/" || request.path == "/index.html") {
                response = handleStaticFile("frontend/index.html");
            } else if (request.path == "/style.css") {
                response = handleStaticFile("frontend/style.css");
            } else if (request.path == "/app.js") {
                response = handleStaticFile("frontend/app.js");
            } else {
                response = HttpResponse::notFound();
            }
            
            boost::asio::write(*client_socket, boost::asio::buffer(response.toString()));
            client_socket->close();
            
            auto end_time = std::chrono::steady_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
            metrics_.recordRequest(response.status_code < 400, duration.count());
            return;
        }
        
        // Check rate limit
        if (rate_limiter_ && !rate_limiter_->allowRequest(client_id)) {
            HttpResponse response = HttpResponse::tooManyRequests();
            boost::asio::write(*client_socket, boost::asio::buffer(response.toString()));
            client_socket->close();
            
            auto end_time = std::chrono::steady_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
            metrics_.recordRequest(false, duration.count());
            return;
        }
        
        // Select backend server
        auto server = load_balancer_->selectServer();
        if (!server) {
            LOG_WARN("No healthy backend servers available");
            HttpResponse response = HttpResponse::serviceUnavailable();
            boost::asio::write(*client_socket, boost::asio::buffer(response.toString()));
            client_socket->close();
            
            auto end_time = std::chrono::steady_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
            metrics_.recordRequest(false, duration.count());
            return;
        }
        
        // Check circuit breaker
        if (circuit_breaker_ && !circuit_breaker_->allowRequest(server->id)) {
            LOG_WARN("Circuit breaker OPEN for server: " + server->address());
            load_balancer_->releaseServer(server);
            HttpResponse response = HttpResponse::serviceUnavailable();
            boost::asio::write(*client_socket, boost::asio::buffer(response.toString()));
            client_socket->close();
            
            auto end_time = std::chrono::steady_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
            metrics_.recordRequest(false, duration.count());
            return;
        }
        
        LOG_DEBUG("Forwarding request to: " + server->address());
        
        // Forward request to backend
        HttpResponse response = forwardRequest(request, server);
        
        // Record result in circuit breaker
        if (circuit_breaker_) {
            if (response.status_code >= 500) {
                circuit_breaker_->recordFailure(server->id);
            } else {
                circuit_breaker_->recordSuccess(server->id);
            }
        }
        
        // Send response to client
        boost::asio::write(*client_socket, boost::asio::buffer(response.toString()));
        
        // Release server connection
        load_balancer_->releaseServer(server);
        client_socket->close();
        
        // Record metrics
        auto end_time = std::chrono::steady_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
        metrics_.recordRequest(response.status_code < 400, duration.count());
        
    } catch (const std::exception& e) {
        LOG_ERROR("Error handling client: " + std::string(e.what()));
    }
}

HttpResponse APIGateway::forwardRequest(const HttpRequest& request, 
                                       std::shared_ptr<BackendServer> server) {
    try {
        boost::asio::io_context io_context;
        boost::asio::ip::tcp::socket socket(io_context);
        boost::asio::ip::tcp::resolver resolver(io_context);
        
        // Connect to backend server
        auto endpoints = resolver.resolve(server->host, std::to_string(server->port));
        boost::asio::connect(socket, endpoints);
        
        // Send request
        boost::asio::write(socket, boost::asio::buffer(request.toString()));
        
        // Read response
        boost::asio::streambuf response_buffer;
        boost::asio::read_until(socket, response_buffer, "\r\n\r\n");
        
        // Read remaining body if Content-Length is specified
        std::string response_str(
            boost::asio::buffers_begin(response_buffer.data()),
            boost::asio::buffers_begin(response_buffer.data()) + response_buffer.size()
        );
        
        // Parse response headers to get content length
        size_t body_start = response_str.find("\r\n\r\n");
        if (body_start != std::string::npos) {
            size_t cl_pos = response_str.find("Content-Length:");
            if (cl_pos != std::string::npos && cl_pos < body_start) {
                size_t cl_end = response_str.find("\r\n", cl_pos);
                std::string cl_str = response_str.substr(cl_pos + 15, cl_end - cl_pos - 15);
                int content_length = std::stoi(cl_str);
                
                int already_read = response_str.length() - body_start - 4;
                if (already_read < content_length) {
                    std::vector<char> remaining(content_length - already_read);
                    boost::asio::read(socket, boost::asio::buffer(remaining));
                    response_str.append(remaining.begin(), remaining.end());
                }
            }
        }
        
        socket.close();
        
        // Parse and return response
        HttpResponse response;
        std::istringstream stream(response_str);
        std::string line;
        
        // Parse status line
        if (std::getline(stream, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::istringstream status_line(line);
            std::string version;
            status_line >> version >> response.status_code >> response.status_message;
        }
        
        // Parse headers
        while (std::getline(stream, line) && line != "\r") {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) break;
            
            size_t colon = line.find(':');
            if (colon != std::string::npos) {
                std::string key = line.substr(0, colon);
                std::string value = line.substr(colon + 1);
                value.erase(0, value.find_first_not_of(" \t"));
                response.headers[key] = value;
            }
        }
        
        // Parse body
        std::ostringstream body_stream;
        body_stream << stream.rdbuf();
        response.body = body_stream.str();
        
        return response;
        
    } catch (const std::exception& e) {
        LOG_ERROR("Error forwarding request to " + server->address() + ": " + 
                 std::string(e.what()));
        return HttpResponse::gatewayTimeout();
    }
}

bool APIGateway::isApiRequest(const std::string& path) const {
    return path == "/api/metrics" || 
           path == "/" || 
           path == "/index.html" || 
           path == "/style.css" || 
           path == "/app.js";
}

HttpResponse APIGateway::handleMetricsRequest() {
    std::ostringstream json;
    json << "{";
    
    // Add basic metrics
    json << "\"total_requests\":" << metrics_.total_requests << ",";
    json << "\"successful_requests\":" << metrics_.successful_requests << ",";
    json << "\"failed_requests\":" << metrics_.failed_requests << ",";
    
    double avg_time = metrics_.total_requests > 0 
        ? static_cast<double>(metrics_.total_response_time_ms) / metrics_.total_requests 
        : 0.0;
    json << "\"avg_response_time\":" << avg_time << ",";
    
    // Add history data
    json << "\"request_rate_history\":[";
    {
        std::lock_guard<std::mutex> lock(metrics_.history_mutex);
        for (size_t i = 0; i < metrics_.request_rate_history.size(); i++) {
            if (i > 0) json << ",";
            json << metrics_.request_rate_history[i];
        }
    }
    json << "],";
    
    json << "\"response_time_history\":[";
    {
        std::lock_guard<std::mutex> lock(metrics_.history_mutex);
        for (size_t i = 0; i < metrics_.response_time_history.size(); i++) {
            if (i > 0) json << ",";
            json << metrics_.response_time_history[i];
        }
    }
    json << "],";
    
    // Add server information
    json << "\"servers\":[";
    auto servers = load_balancer_->getServers();
    for (size_t i = 0; i < servers.size(); i++) {
        if (i > 0) json << ",";
        auto server = servers[i];
        
        json << "{";
        json << "\"url\":\"" << server->address() << "\",";
        json << "\"healthy\":" << (server->is_healthy ? "true" : "false") << ",";
        json << "\"request_count\":" << server->active_connections << ",";
        json << "\"failure_count\":0,";
        json << "\"avg_response_time\":0,";
        
        bool circuit_open = false;
        if (circuit_breaker_) {
            circuit_open = !circuit_breaker_->allowRequest(server->id);
        }
        json << "\"circuit_open\":" << (circuit_open ? "true" : "false");
        json << "}";
    }
    json << "],";
    
    // Add system status
    json << "\"rate_limiter_active\":" << (rate_limiter_ ? "true" : "false") << ",";
    json << "\"health_checker_active\":" << (health_checker_ ? "true" : "false") << ",";
    json << "\"algorithm\":\"Round Robin\"";
    
    json << "}";
    
    HttpResponse response;
    response.status_code = 200;
    response.status_message = "OK";
    response.headers["Content-Type"] = "application/json";
    response.headers["Access-Control-Allow-Origin"] = "*";
    response.body = json.str();
    
    return response;
}

HttpResponse APIGateway::handleStaticFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    
    if (!file.is_open()) {
        return HttpResponse::notFound();
    }
    
    std::ostringstream content;
    content << file.rdbuf();
    
    HttpResponse response;
    response.status_code = 200;
    response.status_message = "OK";
    response.body = content.str();
    
    // Set content type based on file extension
    if (path.ends_with(".html")) {
        response.headers["Content-Type"] = "text/html";
    } else if (path.ends_with(".css")) {
        response.headers["Content-Type"] = "text/css";
    } else if (path.ends_with(".js")) {
        response.headers["Content-Type"] = "application/javascript";
    }
    
    response.headers["Access-Control-Allow-Origin"] = "*";
    
    return response;
}

} // namespace gateway

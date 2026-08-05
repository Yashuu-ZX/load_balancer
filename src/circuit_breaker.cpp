#include "circuit_breaker.h"
#include "logger.h"

namespace gateway {

CircuitBreaker::CircuitBreaker(const Config& config) : config_(config) {
}

bool CircuitBreaker::allowRequest(const std::string& server_id) {
    if (!config_.enabled) {
        return true;
    }
    
    std::lock_guard<std::mutex> lock(mutex_);
    
    // Get or create circuit for this server
    auto it = circuits_.find(server_id);
    if (it == circuits_.end()) {
        circuits_[server_id] = std::make_shared<ServerCircuit>();
        it = circuits_.find(server_id);
    }
    
    auto& circuit = *it->second;
    std::lock_guard<std::mutex> circuit_lock(circuit.mutex);
    
    switch (circuit.state) {
        case CircuitState::CLOSED:
            return true;
            
        case CircuitState::OPEN:
            if (shouldAttemptReset(circuit)) {
                circuit.state = CircuitState::HALF_OPEN;
                circuit.half_open_attempts = 0;
                LOG_INFO("Circuit breaker for " + server_id + " transitioning to HALF_OPEN");
                return true;
            }
            LOG_DEBUG("Circuit breaker OPEN for server: " + server_id);
            return false;
            
        case CircuitState::HALF_OPEN:
            if (circuit.half_open_attempts < config_.half_open_requests) {
                circuit.half_open_attempts++;
                return true;
            }
            return false;
    }
    
    return true;
}

void CircuitBreaker::recordSuccess(const std::string& server_id) {
    if (!config_.enabled) {
        return;
    }
    
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = circuits_.find(server_id);
    if (it == circuits_.end()) {
        return;
    }
    
    auto& circuit = *it->second;
    std::lock_guard<std::mutex> circuit_lock(circuit.mutex);
    
    if (circuit.state == CircuitState::HALF_OPEN) {
        circuit.success_count++;
        if (circuit.success_count >= config_.success_threshold) {
            transitionToClosed(circuit);
            LOG_INFO("Circuit breaker for " + server_id + " transitioned to CLOSED");
        }
    } else if (circuit.state == CircuitState::CLOSED) {
        // Reset failure count on success
        circuit.failure_count = 0;
    }
}

void CircuitBreaker::recordFailure(const std::string& server_id) {
    if (!config_.enabled) {
        return;
    }
    
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = circuits_.find(server_id);
    if (it == circuits_.end()) {
        circuits_[server_id] = std::make_shared<ServerCircuit>();
        it = circuits_.find(server_id);
    }
    
    auto& circuit = *it->second;
    std::lock_guard<std::mutex> circuit_lock(circuit.mutex);
    
    circuit.failure_count++;
    
    if (circuit.state == CircuitState::HALF_OPEN) {
        transitionToOpen(circuit);
        LOG_WARN("Circuit breaker for " + server_id + " transitioned back to OPEN");
    } else if (circuit.state == CircuitState::CLOSED && 
               circuit.failure_count >= config_.failure_threshold) {
        transitionToOpen(circuit);
        LOG_WARN("Circuit breaker for " + server_id + " tripped (OPEN)");
    }
}

CircuitState CircuitBreaker::getState(const std::string& server_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = circuits_.find(server_id);
    if (it == circuits_.end()) {
        return CircuitState::CLOSED;
    }
    std::lock_guard<std::mutex> circuit_lock(it->second->mutex);
    return it->second->state;
}

void CircuitBreaker::reset(const std::string& server_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = circuits_.find(server_id);
    if (it != circuits_.end()) {
        auto& circuit = *it->second;
        std::lock_guard<std::mutex> circuit_lock(circuit.mutex);
        transitionToClosed(circuit);
        LOG_INFO("Circuit breaker for " + server_id + " manually reset");
    }
}

void CircuitBreaker::transitionToOpen(ServerCircuit& circuit) {
    circuit.state = CircuitState::OPEN;
    circuit.open_time = std::chrono::steady_clock::now();
    circuit.success_count = 0;
}

void CircuitBreaker::transitionToClosed(ServerCircuit& circuit) {
    circuit.state = CircuitState::CLOSED;
    circuit.failure_count = 0;
    circuit.success_count = 0;
    circuit.half_open_attempts = 0;
}

bool CircuitBreaker::shouldAttemptReset(const ServerCircuit& circuit) const {
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
        now - circuit.open_time).count();
    return elapsed >= config_.timeout_seconds;
}

} // namespace gateway

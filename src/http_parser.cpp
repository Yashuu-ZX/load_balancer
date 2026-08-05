#include "http_parser.h"
#include <sstream>
#include <algorithm>

namespace gateway {

HttpRequest HttpRequest::parse(const std::string& raw_request) {
    HttpRequest request;
    std::istringstream stream(raw_request);
    std::string line;
    
    // Parse request line: GET /path HTTP/1.1
    if (std::getline(stream, line)) {
        // Remove \r if present
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        
        std::istringstream request_line(line);
        request_line >> request.method >> request.path >> request.version;
    }
    
    // Parse headers
    while (std::getline(stream, line) && line != "\r") {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        
        if (line.empty()) break;
        
        size_t colon = line.find(':');
        if (colon != std::string::npos) {
            std::string key = line.substr(0, colon);
            std::string value = line.substr(colon + 1);
            
            // Trim whitespace
            value.erase(0, value.find_first_not_of(" \t"));
            value.erase(value.find_last_not_of(" \t") + 1);
            
            request.headers[key] = value;
        }
    }
    
    // Parse body (rest of the stream)
    std::ostringstream body_stream;
    body_stream << stream.rdbuf();
    request.body = body_stream.str();
    
    return request;
}

std::string HttpRequest::getClientIp() const {
    // Try X-Forwarded-For first
    auto it = headers.find("X-Forwarded-For");
    if (it != headers.end()) {
        return it->second;
    }
    
    // Try X-Real-IP
    it = headers.find("X-Real-IP");
    if (it != headers.end()) {
        return it->second;
    }
    
    return "unknown";
}

std::string HttpRequest::toString() const {
    std::ostringstream oss;
    oss << method << " " << path << " " << version << "\r\n";
    
    for (const auto& [key, value] : headers) {
        oss << key << ": " << value << "\r\n";
    }
    
    oss << "\r\n" << body;
    return oss.str();
}

std::string HttpResponse::toString() const {
    std::ostringstream oss;
    oss << "HTTP/1.1 " << status_code << " " << status_message << "\r\n";
    
    // Add default headers if not present
    auto headers_copy = headers;
    if (headers_copy.find("Content-Length") == headers_copy.end()) {
        headers_copy["Content-Length"] = std::to_string(body.length());
    }
    if (headers_copy.find("Connection") == headers_copy.end()) {
        headers_copy["Connection"] = "close";
    }
    
    for (const auto& [key, value] : headers_copy) {
        oss << key << ": " << value << "\r\n";
    }
    
    oss << "\r\n" << body;
    return oss.str();
}

HttpResponse HttpResponse::ok(const std::string& body) {
    HttpResponse response;
    response.status_code = 200;
    response.status_message = "OK";
    response.body = body;
    response.headers["Content-Type"] = "text/plain";
    return response;
}

HttpResponse HttpResponse::error(int code, const std::string& message) {
    HttpResponse response;
    response.status_code = code;
    response.status_message = message;
    response.body = message;
    response.headers["Content-Type"] = "text/plain";
    return response;
}

HttpResponse HttpResponse::serviceUnavailable() {
    return error(503, "Service Unavailable - All backend servers are down");
}

HttpResponse HttpResponse::tooManyRequests() {
    HttpResponse response = error(429, "Too Many Requests - Rate limit exceeded");
    response.headers["Retry-After"] = "1";
    return response;
}

HttpResponse HttpResponse::gatewayTimeout() {
    return error(504, "Gateway Timeout - Backend server did not respond");
}

} // namespace gateway

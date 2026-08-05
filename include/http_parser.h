#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace gateway {

/**
 * Simple HTTP request parser
 */
class HttpRequest {
public:
    std::string method;
    std::string path;
    std::string version;
    std::unordered_map<std::string, std::string> headers;
    std::string body;
    
    static HttpRequest parse(const std::string& raw_request);
    std::string getClientIp() const;
    std::string toString() const;
};

/**
 * Simple HTTP response builder
 */
class HttpResponse {
public:
    int status_code = 200;
    std::string status_message = "OK";
    std::unordered_map<std::string, std::string> headers;
    std::string body;
    
    std::string toString() const;
    
    static HttpResponse ok(const std::string& body = "");
    static HttpResponse error(int code, const std::string& message);
    static HttpResponse serviceUnavailable();
    static HttpResponse tooManyRequests();
    static HttpResponse gatewayTimeout();
};

} // namespace gateway

import re

with open('src/gateway.cpp', 'r') as f:
    content = f.read()

do_read_client = '''    void doReadClient() {
        auto self(shared_from_this());
        asio::async_read_until(client_socket_, client_buffer_, "\\r\\n\\r\\n",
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

    void processClientRequest() {'''

content = re.sub(r'    void doReadClient\(\) \{.*?(?=                    // Simple static files routing)', do_read_client, content, flags=re.DOTALL)
content = content.replace('                    // Reverse proxy logic\n                    forwardToBackend();\n                }\n            });\n    }\n\n    void forwardToBackend()', '                    // Reverse proxy logic\n                    forwardToBackend();\n    }\n\n    void forwardToBackend()')

do_read_backend = '''    void doReadBackend() {
        auto self(shared_from_this());
        asio::async_read_until(backend_socket_, backend_buffer_, "\\r\\n\\r\\n",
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
                        size_t end_pos = headers_str.find("\\r\\n", cl_pos);
                        if (end_pos != std::string::npos) {
                            content_length = std::stoull(headers_str.substr(cl_pos + 16, end_pos - cl_pos - 16));
                        }
                    }
                    
                    if (content_length > 0) {
                        size_t have_body = backend_buffer_.size();
                        if (have_body < content_length) {
                            asio::async_read(backend_socket_, backend_buffer_, asio::transfer_exactly(content_length - have_body),
                                [this, self, headers_str, content_length](asio::error_code ec, std::size_t) {
                                    if (gateway_->getCircuitBreaker()) {
                                        gateway_->getCircuitBreaker()->recordSuccess(backend_server_->id);
                                    }
                                    std::string body_str(asio::buffers_begin(backend_buffer_.data()), asio::buffers_begin(backend_buffer_.data()) + backend_buffer_.size());
                                    backend_buffer_.consume(backend_buffer_.size());
                                    doWriteClient(headers_str + body_str);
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
    }'''

content = re.sub(r'    void doReadBackend\(\) \{.*?(?=    void handleBackendFailure\(\) \{)', do_read_backend + '\n\n', content, flags=re.DOTALL)

with open('src/gateway.cpp', 'w') as f:
    f.write(content)

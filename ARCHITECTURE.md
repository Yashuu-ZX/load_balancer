# API Gateway Architecture

## System Overview

This API Gateway is a high-performance reverse proxy with advanced traffic management features. It sits between clients and backend servers, providing load balancing, fault tolerance, and rate limiting.

## Core Components

### 1. HTTP Parser (`http_parser.h/cpp`)
**Purpose**: Parse and construct HTTP messages

**Key Classes**:
- `HttpRequest`: Parses incoming HTTP requests
- `HttpResponse`: Builds HTTP responses

**Implementation Details**:
- Parses request line (method, path, version)
- Extracts headers using simple string parsing
- Supports body content
- Helper methods for common responses (200, 429, 503, 504)

**Example Flow**:
```
Raw bytes → HttpRequest::parse() → HttpRequest object → toString() → Forward to backend
```

### 2. Load Balancer (`load_balancer.h/cpp`)
**Purpose**: Distribute requests across backend servers

**Algorithms Implemented**:

**a) Round Robin**
- Cycles through servers sequentially
- Uses atomic counter for thread safety
- Time Complexity: O(n) where n = number of healthy servers

```cpp
index = (counter++) % healthy_servers.size()
```

**b) Least Connections**
- Selects server with fewest active connections
- Scans all servers to find minimum
- Time Complexity: O(n)

**c) Weighted Round Robin**
- Servers with higher weight get more requests
- Creates expanded list based on weights
- Server with weight=3 appears 3 times in list

**Data Structures**:
- `vector<BackendServer>`: Server list
- `atomic<size_t>` current_index: Thread-safe counter
- `mutex`: Protects server list modifications

### 3. Health Checker (`health_checker.h/cpp`)
**Purpose**: Monitor backend server health

**Algorithm**:
```
Every 5 seconds:
  For each server:
    Try to connect and send GET /health
    If success:
      success_count++
      if success_count >= healthy_threshold:
        Mark server as healthy
    If fail:
      failure_count++
      if failure_count >= unhealthy_threshold:
        Mark server as unhealthy
```

**State Tracking**:
- Maps server_id → failure_count
- Maps server_id → success_count
- Prevents flapping with threshold system

**Design Pattern**: Background worker thread

### 4. Rate Limiter (`rate_limiter.h/cpp`)
**Purpose**: Prevent client abuse using token bucket algorithm

**Token Bucket Algorithm**:
```
Bucket capacity: 150 tokens
Refill rate: 100 tokens/second

On each request:
  1. Refill bucket based on time elapsed
  2. tokens += (elapsed_seconds * refill_rate)
  3. tokens = min(tokens, capacity)
  4. If tokens >= 1:
       tokens -= 1
       return ALLOW
     Else:
       return DENY (429)
```

**Data Structures**:
- `unordered_map<client_id, TokenBucket>`
- Each client gets their own bucket
- Mutex protects bucket map

**Why Token Bucket?**
- Allows burst traffic (up to capacity)
- Smooths out rate over time
- Common in real APIs (AWS, Google, etc.)

### 5. Circuit Breaker (`circuit_breaker.h/cpp`)
**Purpose**: Prevent cascading failures

**State Machine**:
```
CLOSED (normal) ─────┐
     ↑               │
     │               │ 5 failures
     │               ↓
     │            OPEN (reject all)
     │               │
     │               │ Wait 30s
     │               ↓
     └──── HALF_OPEN (test 1 request)
             │     │
         success   fail
```

**States Explained**:

**CLOSED**: Normal operation
- Requests flow through
- Track failures
- If failures >= threshold (5), → OPEN

**OPEN**: Server is failing
- Reject all requests immediately (503)
- Don't even try to contact backend
- After timeout (30s), → HALF_OPEN

**HALF_OPEN**: Testing recovery
- Allow limited requests (1)
- If success count >= threshold (2), → CLOSED
- If failure, → OPEN

**Per-Server Tracking**:
- Each backend server has its own circuit
- Prevents one bad server from affecting others

### 6. API Gateway (`gateway.h/cpp`)
**Purpose**: Main coordinator

**Request Flow**:
```
1. Accept TCP connection (Boost.Asio)
2. Read HTTP request
3. Parse request → HttpRequest
4. Extract client IP
5. Check rate limiter
   - If denied → 429 response
6. Select backend server (load balancer)
   - If none available → 503 response
7. Check circuit breaker
   - If OPEN → 503 response
8. Forward request to backend
9. Read response
10. Record success/failure in circuit breaker
11. Send response to client
12. Release server (decrement active connections)
```

**Threading Model**:
- Main thread: Accepts connections
- Worker threads: Handle requests (thread pool)
- Health check thread: Background monitoring

**Async I/O**:
- Uses Boost.Asio io_context
- Non-blocking accept operations
- Each request handled in separate thread

### 7. Configuration (`config_loader.h/cpp`)
**Purpose**: Parse JSON configuration

**Simple Parser Implementation**:
- Reads JSON line by line
- Identifies sections by keywords
- Parses key:value pairs
- No external JSON library needed

## Thread Safety

**Critical Sections**:
1. Load balancer server list: Protected by mutex
2. Rate limiter bucket map: Protected by mutex
3. Circuit breaker state map: Protected by mutex
4. Logger: Protected by mutex

**Lock-Free Operations**:
- Round-robin counter: Uses atomic operations

## Performance Optimizations

1. **Connection Pooling**: Could be added to reuse backend connections
2. **Request Pipelining**: Currently one-at-a-time per connection
3. **Zero-Copy**: Could use splice() on Linux for forwarding
4. **Lock-Free Data Structures**: Could replace mutexes with lock-free queues

## Scalability Considerations

**Current Limitations**:
- Single-machine only
- No distributed state
- Rate limiting per-instance only

**How to Scale**:
1. **Horizontal Scaling**: Run multiple gateway instances behind L4 load balancer
2. **Distributed Rate Limiting**: Use Redis for shared token buckets
3. **Distributed Circuit Breaker**: Share state via Redis/etcd
4. **Service Discovery**: Integrate with Consul/etcd for dynamic backend list

## Real-World Comparisons

| Feature | Our Gateway | Nginx | HAProxy | AWS API Gateway |
|---------|-------------|-------|---------|-----------------|
| Load Balancing | ✓ | ✓ | ✓ | ✓ |
| Health Checks | ✓ | ✓ | ✓ | ✓ |
| Rate Limiting | ✓ (token bucket) | ✓ (limit_req) | ✓ (stick tables) | ✓ (advanced) |
| Circuit Breaker | ✓ | ✗ | ✗ | ✗ |
| SSL/TLS | ✗ | ✓ | ✓ | ✓ |
| WebSocket | ✗ | ✓ | ✓ | ✓ |

## Testing Strategy

1. **Unit Tests**: Test individual components (would use Google Test)
2. **Integration Tests**: `test_gateway.py` - End-to-end scenarios
3. **Load Tests**: `benchmark.sh` - Performance under load
4. **Chaos Tests**: Kill backend servers, measure recovery

## Future Enhancements

1. **SSL/TLS Support**: Add OpenSSL for HTTPS
2. **HTTP/2**: Upgrade from HTTP/1.1
3. **WebSocket Support**: Bidirectional communication
4. **Metrics Dashboard**: Expose /metrics endpoint (Prometheus format)
5. **Admin API**: Runtime config changes without restart
6. **Request/Response Transformation**: Modify headers, rewrite paths
7. **Caching Layer**: Cache frequent responses
8. **Authentication**: API keys, JWT validation
9. **Logging**: Structured logging (JSON), log levels per module

## CS Concepts Demonstrated

**Computer Networks**:
- TCP socket programming
- HTTP protocol parsing
- Client-server architecture

**Data Structures & Algorithms**:
- Hash maps (rate limiter buckets)
- Circular buffer/queue (round robin)
- Min-heap concept (least connections)
- State machine (circuit breaker)

**Operating Systems**:
- Multi-threading
- Mutexes and locks
- Atomic operations
- Async I/O

**System Design**:
- Load balancing
- Fault tolerance
- Rate limiting
- Horizontal scaling

**Design Patterns**:
- Factory (response builders)
- Strategy (load balancing algorithms)
- State (circuit breaker)
- Observer (health checks)

## Interview Discussion Points

1. **"Why did you use token bucket for rate limiting?"**
   - Allows burst traffic
   - Industry standard (AWS uses it)
   - Simple to implement, mathematically sound

2. **"How would you make this distributed?"**
   - Use Redis for shared state
   - Service discovery for backends
   - Consistent hashing for rate limit sharding

3. **"What's the bottleneck?"**
   - Currently: mutex contention
   - At scale: Network I/O
   - Solution: Lock-free queues, io_uring

4. **"How does it compare to Nginx?"**
   - Nginx is production-grade, decades of optimization
   - Ours demonstrates understanding of concepts
   - Missing features: SSL, HTTP/2, caching

5. **"How would you test this?"**
   - Unit tests for each component
   - Load testing (wrk, ab)
   - Chaos engineering (kill servers)
   - Metrics and monitoring

---

This architecture demonstrates real-world infrastructure patterns used by companies like Netflix, Amazon, and Google.

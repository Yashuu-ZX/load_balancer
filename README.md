# High-Performance API Gateway

A production-grade API Gateway implementation in C++ featuring load balancing, health checks, rate limiting, and circuit breaker patterns.

## 🎯 Features

- **Reverse Proxy**: Routes incoming HTTP requests to backend servers
- **Load Balancing**: Distributes traffic across multiple backends with three strategies:
  - Round Robin
  - Least Connections
  - Weighted Round Robin
- **Health Checks**: Automatically detects and removes unhealthy servers
- **Rate Limiting**: Token bucket algorithm prevents abuse (configurable per-client)
- **Circuit Breaker**: Prevents cascading failures with 3-state protection
- **High Performance**: Async I/O using Boost.Asio, multi-threaded request handling
- **Real-time Dashboard**: Web-based visualization with live metrics, charts, and monitoring
- **Configurable**: JSON configuration file for all settings

## 📐 Architecture

```
Client → API Gateway → [Rate Limiter] → [Circuit Breaker]
                              ↓
                    [Load Balancer: Round Robin]
                              ↓
                    Backend Server 1 / 2 / 3
                              ↑
                    [Health Checker (every 5s)]
```

### Component Breakdown

1. **HTTP Parser**: Parses incoming HTTP/1.1 requests
2. **Rate Limiter**: Token bucket per client IP (default: 100 req/s, burst 150)
3. **Circuit Breaker**: 
   - CLOSED → Normal operation
   - OPEN → Server failing, reject requests
   - HALF_OPEN → Testing recovery
4. **Load Balancer**: Selects healthy backend server
5. **Health Checker**: Background thread pinging servers every 5s

## 🛠️ Prerequisites

- **C++17 compiler** (GCC 7+, Clang 5+, MSVC 2017+)
- **CMake** 3.15+
- **Boost** 1.70+ (system, thread, asio)
- **Python 3** (for test servers)

### Installing Dependencies

**Ubuntu/Debian:**
```bash
sudo apt-get update
sudo apt-get install build-essential cmake libboost-all-dev
```

**macOS:**
```bash
brew install cmake boost
```

**Windows:**
```powershell
# Install vcpkg
git clone https://github.com/Microsoft/vcpkg.git
cd vcpkg
./bootstrap-vcpkg.bat
./vcpkg integrate install
./vcpkg install boost-asio boost-system boost-thread
```

## 🚀 Quick Start

### 1. Build the Gateway

```bash
mkdir build && cd build
cmake ..
cmake --build . --config Release
```

### 2. Start Backend Test Servers

```bash
python test_servers/start_all.py
```

This starts 3 HTTP servers on ports 5001, 5002, 5003.

### 3. Run the Gateway

```bash
./build/api_gateway config/gateway_config.json
```

The gateway will listen on `http://localhost:8080`.

### 4. Test It

```bash
# Simple test
curl http://localhost:8080/api/test

# See load balancing in action
for i in {1..10}; do curl http://localhost:8080/api/test; done

# Run full test suite
python scripts/test_gateway.py
```

### 5. Open the Dashboard (Optional)

Launch the web-based monitoring dashboard:

```bash
# Quick start (automated)
cd frontend
python demo_dashboard.py

# Or manually
python websocket_server.py &
# Then open http://localhost:8080/ in your browser
```

The dashboard provides real-time visualization of:
- Request rates and response times
- Backend server health
- Load distribution
- Request logs and metrics

See [FRONTEND_GUIDE.md](FRONTEND_GUIDE.md) for detailed instructions.

## 📊 Performance Benchmarking

```bash
# Using wrk
wrk -t4 -c100 -d30s http://localhost:8080/api/benchmark

# Using Apache Bench
ab -n 10000 -c 100 http://localhost:8080/api/benchmark
```

**Expected throughput**: 5,000+ req/sec on modern hardware

## ⚙️ Configuration

Edit `config/gateway_config.json`:

```json
{
  "gateway": {
    "host": "0.0.0.0",
    "port": 8080,
    "max_connections": 1000
  },
  "backend_servers": [
    {
      "id": "server1",
      "host": "127.0.0.1",
      "port": 5001,
      "weight": 1
    }
  ],
  "health_check": {
    "enabled": true,
    "interval_seconds": 5,
    "timeout_seconds": 2,
    "unhealthy_threshold": 3,
    "healthy_threshold": 2
  },
  "rate_limiter": {
    "enabled": true,
    "requests_per_second": 100,
    "burst_size": 150
  },
  "circuit_breaker": {
    "enabled": true,
    "failure_threshold": 5,
    "success_threshold": 2,
    "timeout_seconds": 30
  }
}
```

## 🧪 Testing Components

### Test Rate Limiting

```python
import requests
for i in range(200):
    r = requests.get("http://localhost:8080/api/test")
    print(f"{i+1}: {r.status_code}")  # Should see 429 after ~100 requests
```

### Test Circuit Breaker

```bash
# Stop one backend server
# Kill the process running on port 5001

# Make requests - circuit will open after 5 failures
for i in {1..20}; do curl http://localhost:8080/api/test; done
```

### Test Health Checks

```bash
# Watch logs while stopping/starting backend servers
tail -f logs/gateway.log
```

## 📝 API Endpoints

### Gateway Endpoints

- `GET /api/metrics` - JSON metrics (requests, response times, server health)
- `GET /` - Dashboard web interface
- All other requests are proxied to backend servers

### Backend Endpoints

- `GET /api/*` - Proxied to backend
- `POST /api/*` - Proxied to backend
- Backend health endpoint: `GET /health` (used internally)

### Dashboard

Access the real-time monitoring dashboard at `http://localhost:8080/` after starting the gateway.

Features:
- Live request rate charts
- Response time tracking
- Server health status
- Load distribution visualization
- Recent request logs

See [FRONTEND_GUIDE.md](FRONTEND_GUIDE.md) for details.

## 🔧 Development

### Project Structure

```
api_gateway/
├── include/           # Header files
│   ├── gateway.h
│   ├── load_balancer.h
│   ├── health_checker.h
│   ├── rate_limiter.h
│   ├── circuit_breaker.h
│   └── http_parser.h
├── src/               # Implementation
│   ├── main.cpp
│   ├── gateway.cpp
│   └── ...
├── config/            # Configuration files
├── test_servers/      # Python test servers
├── scripts/           # Test and benchmark scripts
└── CMakeLists.txt
```

### Adding a New Load Balancing Strategy

1. Add enum value to `LoadBalancingStrategy`
2. Implement selection logic in `LoadBalancer::select*()`
3. Update config parser

## 🐛 Troubleshooting

**Build errors:**
- Ensure Boost is installed correctly
- Try: `cmake .. -DBoost_USE_STATIC_LIBS=ON`

**"Address already in use":**
- Check if port 8080 is free: `lsof -i :8080` (Unix) or `netstat -ano | findstr :8080` (Windows)
- Change port in config file

**No backend servers available:**
- Ensure test servers are running: `python test_servers/start_all.py`
- Check firewall settings

## 📚 Learning Resources

- **Computer Networks**: HTTP protocol, TCP sockets
- **Algorithms**: Token bucket (rate limiting), circuit breaker state machine
- **System Design**: Load balancing, fault tolerance
- **Concurrency**: Thread pools, async I/O, mutexes

## 📄 License

MIT License - feel free to use in your portfolio!

## 🎓 Interview Talking Points

- "Implemented a production-grade API Gateway similar to Nginx/HAProxy"
- "Achieved 5K+ req/sec throughput using async I/O"
- "Implemented circuit breaker pattern for fault tolerance"
- "Used token bucket algorithm for distributed rate limiting"
- "Health checking with configurable thresholds"

---

**Built with:** C++17 | Boost.Asio | CMake

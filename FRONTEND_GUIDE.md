# Frontend Dashboard Guide

This guide explains how to use the web-based visualization dashboard for the load balancer.

## Overview

The frontend dashboard provides real-time visualization of:
- Request rates and response times
- Backend server health status
- Load distribution across servers
- Recent request logs
- Circuit breaker states
- Rate limiting activity

## Quick Start

### 1. Build the Gateway (if not already done)

```bash
# Windows (PowerShell)
mkdir build -Force
cd build
cmake ..
cmake --build .
```

### 2. Start Backend Test Servers

```bash
# In a new terminal
cd test_servers
python start_all.py
```

This starts 3 backend servers on ports 5001, 5002, and 5003.

### 3. Start the Gateway

```bash
# From the build directory
.\gateway_app.exe  # Windows
./gateway_app      # Linux/Mac
```

The gateway will listen on `http://localhost:8080`

### 4. Launch the Dashboard

**Option A: Automated (Recommended)**
```bash
cd frontend
python demo_dashboard.py
```

This will:
- Install required Python packages
- Check if gateway is running
- Start the WebSocket server
- Open the dashboard in your browser

**Option B: Manual**
```bash
# Install dependencies
cd frontend
pip install -r requirements.txt

# Start WebSocket server
python websocket_server.py

# Open browser to http://localhost:8080/
```

### 5. Generate Test Traffic

```bash
# In a new terminal
cd scripts
python test_gateway.py
```

Watch the dashboard update in real-time!

## Architecture

```
┌─────────────────┐
│   Web Browser   │
│   (Dashboard)   │
└────────┬────────┘
         │ WebSocket (port 8081)
         │ HTTP (port 8080)
         │
┌────────▼────────────────────┐
│  WebSocket Server (Python)  │
│  - Broadcasts metrics       │
│  - Real-time updates        │
└────────┬────────────────────┘
         │ HTTP polling
         │
┌────────▼────────────────────┐
│  C++ Gateway (port 8080)    │
│  - REST API: /api/metrics   │
│  - Serves static files      │
│  - Tracks metrics           │
└────────┬────────────────────┘
         │
┌────────▼────────────────────┐
│  Backend Servers            │
│  - 127.0.0.1:5001           │
│  - 127.0.0.1:5002           │
│  - 127.0.0.1:5003           │
└─────────────────────────────┘
```

## Dashboard Features

### 1. Stats Cards (Top Row)
- **Total Requests**: Cumulative count since gateway started
- **Success Rate**: Percentage of successful requests (2xx/3xx status codes)
- **Avg Response Time**: Mean response time in milliseconds
- **Active Servers**: Number of healthy backend servers

### 2. Request Rate Chart
- Line chart showing requests per second
- Updates every second
- Shows last 60 seconds of history
- Useful for identifying traffic patterns

### 3. Response Time Chart
- Line chart showing average response time
- Updates every second
- Shows last 60 seconds of history
- Helps identify performance degradation

### 4. Backend Servers Panel
Shows status of each backend server:
- **Healthy** (green): Server is responding normally
- **Unhealthy** (red): Server is down or unreachable
- **Circuit Open** (orange): Circuit breaker has tripped

Displays per-server metrics:
- Request count
- Failure count
- Average response time

### 5. Load Distribution Chart
- Bar chart showing request distribution
- Visualizes load balancing effectiveness
- Should be roughly equal for Round Robin strategy

### 6. Recent Requests Log
- Scrollable list of recent requests
- Color-coded by success (green) or failure (red)
- Shows:
  - Timestamp
  - HTTP method (GET, POST, etc.)
  - Request path
  - Status code
  - Duration in milliseconds

### 7. System Status
- Rate Limiter status
- Health Checker status
- Circuit Breaker status
- Current load balancing algorithm

## Testing Scenarios

### Scenario 1: Normal Operation
```bash
# Generate steady traffic
cd scripts
python test_gateway.py --requests 100 --rate 10
```

**Expected**: Dashboard shows even distribution, low response times, all servers healthy.

### Scenario 2: Server Failure
```bash
# Stop one backend server
# In test_servers terminal, press Ctrl+C on one server

# Continue sending requests
python test_gateway.py
```

**Expected**: Dashboard shows one server as unhealthy, requests redistribute to healthy servers.

### Scenario 3: High Load
```bash
# Generate high traffic
for i in {1..1000}; do
  curl http://localhost:8080/api/test &
done
```

**Expected**: Request rate chart spikes, response time may increase, all servers receive load.

### Scenario 4: Rate Limiting
```bash
# Send many requests from same client
for i in {1..100}; do
  curl http://localhost:8080/api/test
done
```

**Expected**: Some requests fail with 429 (Too Many Requests), shown in request log.

## Customization

### Change Update Frequency

**WebSocket Server** (`frontend/websocket_server.py`):
```python
UPDATE_INTERVAL = 1  # Update every 1 second
```

**Frontend Polling** (`frontend/app.js`):
```javascript
const CONFIG = {
    updateInterval: 2000,  // Poll every 2 seconds if WebSocket fails
    // ...
};
```

### Change Colors/Theme

Edit `frontend/style.css`:
```css
:root {
    --primary-color: #6366f1;    /* Change this */
    --success-color: #10b981;    /* And this */
    --danger-color: #ef4444;     /* And this */
    /* ... */
}
```

### Add Custom Metrics

1. **Collect in Gateway** (`src/gateway.cpp`):
```cpp
// Add to Metrics struct in gateway.h
std::atomic<uint64_t> custom_metric{0};

// Record it somewhere
metrics_.custom_metric++;

// Expose in handleMetricsRequest()
json << "\"custom_metric\":" << metrics_.custom_metric << ",";
```

2. **Display in Dashboard** (`frontend/app.js`):
```javascript
// Add in updateDashboard()
document.getElementById('customMetric').textContent = data.custom_metric;
```

3. **Add HTML element** (`frontend/index.html`):
```html
<div class="stat-card">
    <div class="stat-icon">📊</div>
    <div class="stat-content">
        <div class="stat-label">Custom Metric</div>
        <div class="stat-value" id="customMetric">0</div>
    </div>
</div>
```

## Troubleshooting

### Dashboard shows "Disconnected"

**Cause**: WebSocket server not running

**Fix**:
```bash
cd frontend
python websocket_server.py
```

### No metrics displayed

**Cause**: Gateway not running or not accessible

**Fix**:
```bash
# Test gateway API
curl http://localhost:8080/api/metrics

# If fails, restart gateway
cd build
.\gateway_app.exe
```

### WebSocket server won't start

**Cause**: Missing dependencies

**Fix**:
```bash
pip install websockets aiohttp
```

### Port already in use

**Cause**: Another process is using port 8080 or 8081

**Fix Windows**:
```powershell
# Find process using port 8080
netstat -ano | findstr :8080

# Kill it (replace PID with actual process ID)
taskkill /PID <PID> /F
```

**Fix Linux/Mac**:
```bash
# Find and kill process
lsof -ti:8080 | xargs kill -9
```

### Charts not rendering

**Cause**: Chart.js CDN not accessible

**Fix**: Ensure internet connection, or download Chart.js locally:
```bash
# Download Chart.js
cd frontend
curl -o chart.min.js https://cdn.jsdelivr.net/npm/chart.js@4.4.0/dist/chart.umd.min.js

# Update index.html to use local file
<script src="chart.min.js"></script>
```

## Performance Considerations

- **WebSocket Updates**: Default 1 second interval is good for real-time monitoring
- **History Length**: Charts keep 60 data points (1 minute of history)
- **Log Entries**: Max 50 entries in request log
- **Browser**: Chrome/Firefox recommended for best performance

## API Reference

### GET /api/metrics

Returns current metrics as JSON:

```json
{
  "total_requests": 1234,
  "successful_requests": 1200,
  "failed_requests": 34,
  "avg_response_time": 45.6,
  "request_rate_history": [10, 12, 15, ...],
  "response_time_history": [43, 45, 44, ...],
  "servers": [
    {
      "url": "http://127.0.0.1:5001",
      "healthy": true,
      "request_count": 400,
      "failure_count": 0,
      "avg_response_time": 42.3,
      "circuit_open": false
    }
  ],
  "rate_limiter_active": true,
  "health_checker_active": true,
  "algorithm": "Round Robin"
}
```

### WebSocket Messages

**From Server**:
```json
{
  "type": "metrics",
  "timestamp": "2026-08-04T23:45:12.123Z",
  ...metrics data...
}
```

**From Client** (optional):
```json
{
  "type": "ping"
}
```

## Production Deployment

For production use:

1. **Security**: Add authentication to `/api/metrics` endpoint
2. **HTTPS**: Use TLS for WebSocket (WSS) and HTTPS
3. **Scaling**: Run multiple WebSocket servers behind a load balancer
4. **Monitoring**: Add alerting based on metrics
5. **Logging**: Collect and analyze dashboard access logs

## File Structure

```
frontend/
├── index.html              # Dashboard HTML
├── style.css              # Dashboard styles
├── app.js                 # Dashboard JavaScript
├── websocket_server.py    # WebSocket bridge server
├── demo_dashboard.py      # Automated demo launcher
├── requirements.txt       # Python dependencies
└── README.md             # Detailed documentation
```

## Contributing

To improve the dashboard:

1. Fork the repository
2. Make changes to frontend files
3. Test thoroughly
4. Submit a pull request

## Support

- **Documentation**: See `frontend/README.md` for more details
- **Issues**: Report bugs via GitHub issues
- **Questions**: Check the main project README.md

## License

Part of the Load Balancer project. See main LICENSE file.

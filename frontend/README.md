# Load Balancer Frontend Dashboard

A real-time visualization dashboard for monitoring the load balancer's performance, server health, and request distribution.

## Features

- **Real-time Metrics**: Live updates via WebSocket connection
- **Request Rate Monitoring**: Track requests per second over time
- **Response Time Analytics**: Visualize average response times
- **Server Health Status**: Monitor backend server availability
- **Load Distribution**: See how requests are distributed across servers
- **Request Logging**: View recent requests with status codes and durations
- **Circuit Breaker Status**: Monitor circuit breaker states
- **Rate Limiter Info**: Track rate limiting activity

## Architecture

The frontend consists of three components:

1. **HTML/CSS/JS Dashboard** (`index.html`, `style.css`, `app.js`)
   - Modern, responsive web interface
   - Chart.js for data visualization
   - Dark theme optimized for monitoring

2. **C++ Gateway API** (Modified in `src/gateway.cpp`)
   - REST API endpoint: `/api/metrics`
   - Serves static frontend files
   - Tracks metrics and request history

3. **Python WebSocket Server** (`websocket_server.py`)
   - Bridges gateway API to WebSocket clients
   - Real-time metric broadcasting
   - Runs on port 8081

## Prerequisites

### For the Gateway (C++)
- Already installed (from main project)
- Gateway must be compiled and running on port 8080

### For the WebSocket Server (Python)
```bash
pip install websockets aiohttp
```

Or using requirements.txt:
```bash
pip install -r requirements.txt
```

## Quick Start

### Option 1: Using the Demo Script (Easiest)

```bash
# Run everything with one command
python demo_dashboard.py
```

This will:
1. Check if the gateway is running
2. Start the WebSocket server
3. Open the dashboard in your browser

### Option 2: Manual Setup

#### Step 1: Rebuild the Gateway
```bash
cd ..
mkdir -p build
cd build
cmake ..
cmake --build .
```

#### Step 2: Start the Gateway
```bash
# From the build directory
./gateway_app
```

The gateway will start on `http://localhost:8080`

#### Step 3: Start Backend Test Servers
```bash
# In a new terminal
cd test_servers
python start_all.py
```

This starts 3 backend servers on ports 5001, 5002, 5003

#### Step 4: Start the WebSocket Server
```bash
# In a new terminal
cd frontend
python websocket_server.py
```

The WebSocket server will start on `ws://localhost:8081`

#### Step 5: Open the Dashboard

**Option A: Via Gateway (Recommended)**
Open your browser to: `http://localhost:8080/`

**Option B: Direct File Access**
Open `frontend/index.html` directly in your browser

## Usage

### Dashboard Sections

1. **Stats Cards** (Top)
   - Total Requests
   - Success Rate
   - Average Response Time
   - Active Servers

2. **Request Rate Chart**
   - Real-time line chart showing requests per second
   - Updates every second

3. **Response Time Chart**
   - Average response time over the last 60 seconds
   - Helps identify performance issues

4. **Backend Servers Panel**
   - Lists all configured backend servers
   - Shows health status (Healthy/Unhealthy/Circuit Open)
   - Displays metrics per server

5. **Load Distribution Chart**
   - Bar chart showing request distribution
   - Helps verify load balancing algorithm

6. **Recent Requests Log**
   - Scrollable list of recent requests
   - Color-coded by status (success/error)
   - Shows method, path, status code, and duration

7. **System Status**
   - Rate Limiter status
   - Health Checker status
   - Circuit Breaker status
   - Load Balancing algorithm

### Generating Test Traffic

Use the provided test script to generate sample traffic:

```bash
cd scripts
python test_gateway.py
```

Or use curl:
```bash
# Simple request
curl http://localhost:8080/api/test

# Generate load
for i in {1..100}; do
  curl http://localhost:8080/api/test &
done
```

## Configuration

### Changing Ports

**Gateway Port** (default: 8080)
Edit `config/gateway_config.json`:
```json
{
  "port": 8080
}
```

**WebSocket Port** (default: 8081)
Edit `frontend/websocket_server.py`:
```python
WS_PORT = 8081
```

Then update `frontend/app.js`:
```javascript
const CONFIG = {
    wsUrl: 'ws://localhost:8081',
    // ...
};
```

### Update Interval

To change how often metrics are fetched:

**WebSocket Server** (`websocket_server.py`):
```python
UPDATE_INTERVAL = 1  # seconds
```

**Frontend Fallback** (`app.js`):
```javascript
const CONFIG = {
    updateInterval: 2000,  // milliseconds
    // ...
};
```

## Troubleshooting

### Dashboard shows "Disconnected"

**Problem**: WebSocket server is not running or unreachable

**Solution**:
```bash
# Check if WebSocket server is running
netstat -an | grep 8081

# Start the WebSocket server
cd frontend
python websocket_server.py
```

### No metrics showing

**Problem**: Gateway is not running or not accessible

**Solution**:
```bash
# Test gateway API directly
curl http://localhost:8080/api/metrics

# If not working, rebuild and start the gateway
cd build
cmake --build .
./gateway_app
```

### WebSocket server errors

**Problem**: Missing Python dependencies

**Solution**:
```bash
pip install websockets aiohttp
```

**Problem**: Port 8081 already in use

**Solution**:
```bash
# Find the process using the port
netstat -ano | findstr :8081  # Windows
lsof -i :8081                  # Linux/Mac

# Kill it or change WS_PORT in websocket_server.py
```

### Charts not rendering

**Problem**: Chart.js failed to load

**Solution**:
- Ensure you have internet connection (Chart.js loads from CDN)
- Or download Chart.js locally and update the script tag in index.html

### Static files not loading from gateway

**Problem**: Gateway can't find frontend files

**Solution**:
- Ensure you run the gateway from the project root directory
- Or use the direct file access method (open index.html in browser)

## Browser Compatibility

- Chrome 90+ ✅
- Firefox 88+ ✅
- Safari 14+ ✅
- Edge 90+ ✅

WebSockets and ES6 features are required.

## Development

### Modifying the Dashboard

1. Edit HTML structure: `index.html`
2. Edit styles: `style.css`
3. Edit behavior: `app.js`

Changes to HTML/CSS/JS take effect immediately (refresh browser).

### Adding New Metrics

1. **In Gateway** (`src/gateway.cpp`):
   ```cpp
   // Add to Metrics struct
   std::atomic<uint64_t> my_new_metric{0};
   
   // Update in handleMetricsRequest()
   json << "\"my_new_metric\":" << metrics_.my_new_metric << ",";
   ```

2. **In Frontend** (`app.js`):
   ```javascript
   // Use the metric in updateDashboard()
   document.getElementById('myMetric').textContent = data.my_new_metric;
   ```

3. Rebuild the gateway and refresh the page

## Performance

- **CPU**: ~1-2% (WebSocket server)
- **Memory**: ~20MB (WebSocket server + browser)
- **Network**: ~1KB/s per client (with 1s update interval)

The dashboard is lightweight and suitable for production monitoring.

## Screenshots

### Dashboard Overview
![Dashboard showing real-time metrics with charts and server status]

### Key Features
- 📊 Live request rate visualization
- ⚡ Response time tracking
- 🖥️ Server health monitoring
- 🔀 Load distribution analysis
- 📝 Request logging

## License

Part of the Load Balancer project. See main project LICENSE.

## Support

For issues related to:
- **Dashboard UI/UX**: Check browser console for errors
- **WebSocket connectivity**: Check `websocket_server.py` logs
- **Gateway metrics**: Check gateway logs
- **General issues**: See main project documentation

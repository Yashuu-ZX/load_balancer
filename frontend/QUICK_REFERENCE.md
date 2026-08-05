# Dashboard Quick Reference Card

## 🚀 One-Command Start

```bash
cd frontend && python demo_dashboard.py
```

## 📋 Manual Start Checklist

- [ ] Gateway running on port 8080
- [ ] Backend servers running (ports 5001-5003)
- [ ] WebSocket server started: `python websocket_server.py`
- [ ] Browser open to: `http://localhost:8080/`

## 🔗 Important URLs

| Service | URL |
|---------|-----|
| Dashboard | `http://localhost:8080/` |
| Metrics API | `http://localhost:8080/api/metrics` |
| WebSocket | `ws://localhost:8081` |

## 📊 Dashboard Sections

| Section | What It Shows |
|---------|---------------|
| **Stats Cards** | Total requests, success rate, avg response time, active servers |
| **Request Rate** | Real-time requests/sec line chart |
| **Response Time** | Average latency line chart |
| **Backend Servers** | Health status, metrics per server |
| **Load Distribution** | Bar chart of request distribution |
| **Request Log** | Recent requests with status codes |
| **System Status** | Rate limiter, health checker, circuit breaker states |

## 🎨 Status Colors

| Color | Meaning |
|-------|---------|
| 🟢 Green | Healthy, Success, Active |
| 🟠 Orange | Warning, Circuit Open, 4xx errors |
| 🔴 Red | Unhealthy, Error, 5xx errors |
| 🔵 Blue | Information, Connecting |

## 🧪 Test Commands

```bash
# Simple test
curl http://localhost:8080/api/test

# Generate load
cd scripts && python test_gateway.py

# Windows load test
for /L %i in (1,1,100) do @curl http://localhost:8080/api/test

# Linux/Mac load test
for i in {1..100}; do curl http://localhost:8080/api/test; done
```

## 🛠️ Troubleshooting Quick Fixes

| Problem | Solution |
|---------|----------|
| "Disconnected" status | `python websocket_server.py` |
| No metrics | Check gateway: `curl localhost:8080/api/metrics` |
| Port in use | Change port in config or kill process |
| Charts not showing | Check internet (Chart.js from CDN) |
| Python errors | `pip install websockets aiohttp` |

## ⚙️ Configuration Quick Edits

**Change WebSocket port** (`websocket_server.py`):
```python
WS_PORT = 8081  # Change this
```

**Change update interval** (`websocket_server.py`):
```python
UPDATE_INTERVAL = 1  # seconds
```

**Change gateway port** (`config/gateway_config.json`):
```json
{"gateway": {"port": 8080}}
```

## 📦 Dependencies

```bash
# Install all
pip install websockets aiohttp

# Or use requirements
pip install -r requirements.txt
```

## 🔍 Debug Commands

```bash
# Check gateway API
curl http://localhost:8080/api/metrics

# Check ports (Windows)
netstat -ano | findstr :8080
netstat -ano | findstr :8081

# Check ports (Linux/Mac)
lsof -i :8080
lsof -i :8081

# Test WebSocket (Python)
python -c "import websockets; print('websockets installed')"
```

## 📂 Key Files

| File | Purpose |
|------|---------|
| `index.html` | Dashboard UI |
| `style.css` | Dashboard styling |
| `app.js` | Dashboard logic |
| `websocket_server.py` | WebSocket bridge |
| `demo_dashboard.py` | Auto launcher |

## 🎯 Quick Scenarios

### Scenario: Show Load Balancing
```bash
# Terminal 1: Start everything
python demo_dashboard.py

# Terminal 2: Generate requests
for i in {1..50}; do curl http://localhost:8080/api/test; sleep 0.1; done
```
**Watch**: Load distribution chart should show even bars

### Scenario: Test Server Failure
```bash
# Stop one backend server (Ctrl+C on test server)
# Keep sending requests
# Watch: Server turns red, requests go to others
```

### Scenario: Test Rate Limiting
```bash
# Rapid requests
for i in {1..200}; do curl http://localhost:8080/api/test; done
# Watch: Some requests fail with 429 status
```

## 🎓 Interview Talking Points

- "Built real-time monitoring dashboard with WebSocket"
- "Implemented metrics collection in C++ gateway"
- "Used Chart.js for data visualization"
- "Created Python bridge for real-time updates"
- "Responsive design with dark theme"
- "Tracks requests/sec, response times, server health"

## 📱 Mobile/Tablet

The dashboard is responsive! Works on:
- Desktop (best experience)
- Tablets (good)
- Mobile phones (readable, limited space)

## ⌨️ Keyboard Shortcuts

No custom shortcuts, but browser shortcuts work:
- `Ctrl+R` / `Cmd+R`: Refresh dashboard
- `F5`: Reload page
- `F12`: Open developer console

## 🔐 Security Note

**Warning**: Dashboard has no authentication!

For production:
- Add basic auth to `/api/metrics`
- Use HTTPS/WSS
- Restrict by IP
- Add API keys

## 📚 Full Documentation

- **Setup Guide**: `FRONTEND_GUIDE.md`
- **Features**: `frontend/FEATURES.md`
- **Detailed Docs**: `frontend/README.md`
- **Implementation**: `DASHBOARD_SUMMARY.md`

## 💡 Tips

1. **Keep WebSocket server running** for real-time updates
2. **Generate traffic** to see charts come alive
3. **Stop/start servers** to test health checks
4. **Multiple browsers** can view dashboard simultaneously
5. **Check browser console** (F12) if issues occur

## 📞 Getting Help

1. Check `FRONTEND_GUIDE.md` troubleshooting section
2. Verify all services are running
3. Check logs for errors
4. Test API endpoint directly with curl
5. Open browser console for JS errors

---

**Remember**: Dashboard requires gateway + WebSocket server running!

**Quick health check**:
```bash
curl http://localhost:8080/api/metrics && echo "✓ Gateway OK"
```

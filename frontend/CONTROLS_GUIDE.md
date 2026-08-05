# Dashboard Controls Guide

## 🎮 New Interactive Controls

### Header Controls

#### ▶️ Start Button
**Purpose**: Start the automatic traffic generator

**How to use**:
1. Configure settings in the "Traffic Generator" panel (scroll down)
2. Click the Start button
3. Watch real-time metrics update as requests are generated

**Visual feedback**: Button becomes disabled, Stop button becomes enabled

#### ⏸️ Stop Button
**Purpose**: Stop the currently running traffic generator

**How to use**:
- Click to immediately stop generating traffic
- Stats will show final counts before resetting

#### 🔄 Reset Button
**Purpose**: Clear all metrics and start fresh

**What it does**:
- Clears all charts
- Resets counters to zero
- Clears request logs
- **Warning**: This action cannot be undone!

**How to use**:
1. Click the Reset button
2. Confirm the action in the popup dialog

#### 📥 Export Button
**Purpose**: Download metrics as JSON file

**What it exports**:
- Current statistics (total requests, success rate, etc.)
- Historical data (request rates, response times)
- Timestamp of export

**How to use**:
1. Click Export
2. File downloads automatically as `load-balancer-metrics-[timestamp].json`

### Request Log Controls

#### 🗑️ Clear Button
**Purpose**: Clear all request log entries

**How to use**:
- Click to remove all entries from the request log
- Does not affect metrics or charts

#### ⏸️ Pause Button  
**Purpose**: Pause/Resume logging of new requests

**How to use**:
- Click once to pause logging (button changes to "▶️ Resume")
- Click again to resume logging
- Useful when analyzing specific requests

**Visual feedback**: Button text changes between "⏸️ Pause" and "▶️ Resume"

### System Status Panel

#### 🔄 Refresh Button
**Purpose**: Manually fetch latest metrics from gateway

**How to use**:
- Click to immediately update all dashboard data
- Shows notification confirming refresh

## 🎯 Traffic Generator Panel

### Configuration Options

#### Requests per Second (Slider)
- **Range**: 1 - 50 req/s
- **Default**: 5 req/s
- **How to use**: Drag slider to adjust traffic rate
- **Live preview**: Value updates in real-time

#### Duration (Input)
- **Range**: 5 - 300 seconds
- **Default**: 30 seconds
- **How to use**: Type or use arrows to adjust
- **Calculation**: Total requests = Rate × Duration

#### Target Endpoint (Dropdown)
- **Options**:
  - `/api/test` - Basic test endpoint
  - `/api/health` - Health check endpoint
  - `/api/random` - Random response endpoint
- **Default**: `/api/test`

### Traffic Statistics

#### Generated
Shows the number of requests generated so far in current run

#### Remaining  
Shows how many requests are left before automatic stop

### Example Usage Scenarios

#### Scenario 1: Light Testing
```
Rate: 5 req/s
Duration: 30 seconds
Total: 150 requests
```

#### Scenario 2: Load Testing
```
Rate: 20 req/s
Duration: 60 seconds
Total: 1200 requests
```

#### Scenario 3: Stress Testing
```
Rate: 50 req/s
Duration: 120 seconds
Total: 6000 requests
```

## 🔔 Notifications

The dashboard shows toast notifications for various actions:

### Success (Green ✓)
- Traffic generator started
- Metrics exported
- Metrics refreshed

### Info (Blue ℹ)
- Traffic generator stopped
- Logging paused/resumed
- Logs cleared

### Warning (Orange ⚠)
- Reset failed (fallback to local clear)

### Error (Red ✗)
- Connection errors
- Failed operations

## ⌨️ Keyboard Shortcuts

Currently no keyboard shortcuts are implemented, but you can suggest additions!

## 📱 Mobile Support

All controls are touch-friendly and work on:
- Tablets
- Large phones (landscape recommended)
- Desktop browsers

## 💡 Pro Tips

### Tip 1: Monitor During Traffic Generation
Start the traffic generator and watch:
- Request rate chart climb
- Load distribution balance across servers
- Request log fill with entries
- Response times stay consistent

### Tip 2: Export Before Reset
Always export metrics before resetting if you want to keep historical data

### Tip 3: Pause Logs for Analysis
When investigating a specific issue:
1. Pause request logging
2. Scroll through existing entries
3. Resume when ready

### Tip 4: Use Different Endpoints
Test different behaviors by switching target endpoints:
- `/api/test` - Consistent responses
- `/api/health` - Server health checks
- `/api/random` - Variable responses

### Tip 5: Gradual Load Increase
Test system capacity by running multiple sessions:
1. Start with 5 req/s for 30s
2. Observe metrics
3. Reset
4. Try 10 req/s for 30s
5. Continue increasing until you see degradation

## 🐛 Troubleshooting

### Traffic Generator Not Working
**Issue**: Click Start but no requests appear

**Solutions**:
1. Check if gateway is running: `Test-NetConnection localhost -Port 8080`
2. Check browser console (F12) for errors
3. Verify backend servers are running
4. Try a lower rate (1-2 req/s) first

### Export Button Does Nothing
**Issue**: Click Export but no download

**Solutions**:
1. Check browser's download permissions
2. Check if popup blocker is active
3. Look for download in browser's download history

### Reset Doesn't Clear Gateway Metrics
**Note**: Reset only clears dashboard data, not gateway's internal counters

**To reset gateway**: Restart the gateway service

### Buttons Disabled/Unresponsive
**Issue**: Buttons appear grayed out

**Solutions**:
1. Check if operation is already running (e.g., traffic generator active)
2. Refresh the page (F5)
3. Check browser console for JavaScript errors

## 🎓 Advanced Usage

### Combine with External Tools

#### Using with cURL
```bash
# While dashboard is running, also send manual requests
curl http://localhost:8080/api/test
```

#### Using with Python
```python
import requests
import time

# Generate custom traffic pattern
for i in range(10):
    requests.get("http://localhost:8080/api/test")
    time.sleep(0.1)
```

### Analyze Exported Data

Exported JSON can be analyzed with tools like:
- Excel/Sheets (convert JSON to CSV)
- Python pandas
- jq command line tool
- Online JSON viewers

Example jq usage:
```bash
cat load-balancer-metrics-*.json | jq '.stats'
```

## 📊 Metrics Interpretation

### Request Rate Chart
- **Spikes**: Indicate burst traffic
- **Flat line**: Steady traffic
- **Drop to zero**: Traffic generator stopped or no requests

### Response Time Chart
- **Increasing trend**: System under load
- **Stable**: System handling load well
- **Spikes**: Possible server issues or network delays

### Load Distribution
- **Even bars**: Good load balancing
- **One tall bar**: Possible server preference issue
- **Missing bars**: Server(s) down

## 🔮 Future Features

Potential additions (not yet implemented):
- [ ] Keyboard shortcuts
- [ ] Dark/Light theme toggle
- [ ] Custom traffic patterns (spike, ramp, etc.)
- [ ] Alert thresholds
- [ ] Historical comparison
- [ ] Multiple endpoint targets at once
- [ ] Request replay from logs

## 📚 Related Documentation

- **Main Guide**: `FRONTEND_GUIDE.md`
- **Quick Reference**: `QUICK_REFERENCE.md`
- **Features**: `FEATURES.md`
- **Technical Details**: `README.md`

---

**Last Updated**: Dashboard v2.0 with Interactive Controls
**Questions?**: Check the main documentation or browser console for errors

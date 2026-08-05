#!/bin/bash
# Shell script to start the dashboard on Linux/Mac

set -e

echo "========================================"
echo "  Load Balancer Dashboard Launcher"
echo "========================================"
echo ""

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
CYAN='\033[0;36m'
NC='\033[0m' # No Color

# Check if Python is installed
if ! command -v python3 &> /dev/null; then
    echo -e "${RED}[ERROR] Python 3 is not installed${NC}"
    echo "Please install Python 3.8 or later"
    exit 1
fi

echo -e "${GREEN}[INFO] Python found: $(python3 --version)${NC}"
echo ""

# Install dependencies
echo -e "${CYAN}[INFO] Checking dependencies...${NC}"
python3 -m pip install -q websockets aiohttp 2>/dev/null || {
    echo -e "${YELLOW}[WARNING] Failed to install dependencies${NC}"
    echo "Please run: pip3 install websockets aiohttp"
}

echo -e "${GREEN}[INFO] Dependencies ready${NC}"
echo ""

# Check if gateway is running
echo -e "${CYAN}[INFO] Checking gateway...${NC}"
if curl -s http://localhost:8080/api/metrics > /dev/null 2>&1; then
    echo -e "${GREEN}[SUCCESS] Gateway is running${NC}"
else
    echo -e "${YELLOW}[WARNING] Gateway is not running on port 8080${NC}"
    echo "Please start the gateway first:"
    echo "  cd ../build"
    echo "  ./gateway_app"
    echo ""
    read -p "Continue anyway? (y/n) " -n 1 -r
    echo ""
    if [[ ! $REPLY =~ ^[Yy]$ ]]; then
        exit 1
    fi
fi

echo ""

# Start WebSocket server in background
echo -e "${CYAN}[INFO] Starting WebSocket server...${NC}"
python3 websocket_server.py &
WS_PID=$!

# Wait for server to start
sleep 2

# Check if process is still running
if ps -p $WS_PID > /dev/null; then
    echo -e "${GREEN}[SUCCESS] WebSocket server started (PID: $WS_PID)${NC}"
else
    echo -e "${RED}[ERROR] WebSocket server failed to start${NC}"
    exit 1
fi

echo ""

# Open browser
echo -e "${CYAN}[INFO] Opening dashboard in browser...${NC}"
if command -v xdg-open &> /dev/null; then
    xdg-open http://localhost:8080/ &
elif command -v open &> /dev/null; then
    open http://localhost:8080/ &
else
    echo -e "${YELLOW}[INFO] Please open http://localhost:8080/ in your browser${NC}"
fi

echo ""
echo "========================================"
echo "  Dashboard is now running!"
echo "========================================"
echo ""
echo "  Dashboard: http://localhost:8080/"
echo "  Metrics API: http://localhost:8080/api/metrics"
echo "  WebSocket: ws://localhost:8081"
echo ""
echo -e "${YELLOW}Press Ctrl+C to stop the WebSocket server...${NC}"
echo ""

# Cleanup on exit
trap "echo ''; echo 'Stopping WebSocket server...'; kill $WS_PID 2>/dev/null; echo 'Dashboard stopped'; exit 0" INT TERM

# Wait for interrupt
wait $WS_PID

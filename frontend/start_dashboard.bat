@echo off
REM Batch script to start the dashboard on Windows

echo ========================================
echo   Load Balancer Dashboard Launcher
echo ========================================
echo.

REM Check if Python is installed
python --version >nul 2>&1
if errorlevel 1 (
    echo [ERROR] Python is not installed or not in PATH
    echo Please install Python 3.8 or later from python.org
    pause
    exit /b 1
)

echo [INFO] Python found
echo.

REM Install dependencies
echo [INFO] Checking dependencies...
python -m pip install -q websockets aiohttp 2>nul
if errorlevel 1 (
    echo [WARNING] Failed to install dependencies
    echo Please run: pip install websockets aiohttp
    pause
)

echo [INFO] Dependencies ready
echo.

REM Check if gateway is running
echo [INFO] Checking gateway...
curl -s http://localhost:8080/api/metrics >nul 2>&1
if errorlevel 1 (
    echo [WARNING] Gateway is not running on port 8080
    echo Please start the gateway first:
    echo   cd ..\build
    echo   gateway_app.exe
    echo.
    choice /C YN /M "Continue anyway"
    if errorlevel 2 exit /b 1
)

echo [SUCCESS] Gateway is running
echo.

REM Start WebSocket server
echo [INFO] Starting WebSocket server...
start "WebSocket Server" python websocket_server.py

REM Wait a bit for server to start
timeout /t 2 /nobreak >nul

echo [SUCCESS] WebSocket server started
echo.

REM Open browser
echo [INFO] Opening dashboard in browser...
start http://localhost:8080/

echo.
echo ========================================
echo   Dashboard is now running!
echo ========================================
echo.
echo   Dashboard: http://localhost:8080/
echo   Metrics API: http://localhost:8080/api/metrics
echo   WebSocket: ws://localhost:8081
echo.
echo Press any key to stop the WebSocket server...
pause >nul

REM Clean up
taskkill /FI "WINDOWTITLE eq WebSocket Server*" >nul 2>&1

echo.
echo [INFO] Dashboard stopped
pause

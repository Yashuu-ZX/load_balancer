#!/usr/bin/env python3
"""
Demo script to launch the load balancer dashboard
Automatically starts all required components and opens the browser
"""

import subprocess
import time
import sys
import os
import webbrowser
import signal
import requests
from pathlib import Path

# Configuration
GATEWAY_URL = "http://localhost:8080"
GATEWAY_METRICS_URL = f"{GATEWAY_URL}/api/metrics"
DASHBOARD_URL = f"{GATEWAY_URL}/"
WS_SERVER_SCRIPT = "websocket_server.py"

# ANSI color codes
class Colors:
    HEADER = '\033[95m'
    OKBLUE = '\033[94m'
    OKCYAN = '\033[96m'
    OKGREEN = '\033[92m'
    WARNING = '\033[93m'
    FAIL = '\033[91m'
    ENDC = '\033[0m'
    BOLD = '\033[1m'

def print_header(text):
    print(f"\n{Colors.HEADER}{Colors.BOLD}{'='*60}{Colors.ENDC}")
    print(f"{Colors.HEADER}{Colors.BOLD}{text:^60}{Colors.ENDC}")
    print(f"{Colors.HEADER}{Colors.BOLD}{'='*60}{Colors.ENDC}\n")

def print_success(text):
    print(f"{Colors.OKGREEN}✓ {text}{Colors.ENDC}")

def print_error(text):
    print(f"{Colors.FAIL}✗ {text}{Colors.ENDC}")

def print_warning(text):
    print(f"{Colors.WARNING}⚠ {text}{Colors.ENDC}")

def print_info(text):
    print(f"{Colors.OKCYAN}ℹ {text}{Colors.ENDC}")

def check_dependencies():
    """Check if required Python packages are installed"""
    print_info("Checking Python dependencies...")
    
    try:
        import websockets
        print_success("websockets module found")
    except ImportError:
        print_error("websockets module not found")
        print_info("Installing websockets...")
        subprocess.run([sys.executable, "-m", "pip", "install", "websockets"], check=True)
        print_success("websockets installed")
    
    try:
        import aiohttp
        print_success("aiohttp module found")
    except ImportError:
        print_error("aiohttp module not found")
        print_info("Installing aiohttp...")
        subprocess.run([sys.executable, "-m", "pip", "install", "aiohttp"], check=True)
        print_success("aiohttp installed")

def check_gateway():
    """Check if the gateway is running"""
    print_info("Checking gateway status...")
    
    try:
        response = requests.get(GATEWAY_METRICS_URL, timeout=2)
        if response.status_code == 200:
            print_success(f"Gateway is running at {GATEWAY_URL}")
            return True
        else:
            print_warning(f"Gateway returned status {response.status_code}")
            return False
    except requests.exceptions.ConnectionError:
        print_error("Gateway is not running or not accessible")
        return False
    except requests.exceptions.Timeout:
        print_warning("Gateway is slow to respond")
        return False
    except Exception as e:
        print_error(f"Error checking gateway: {e}")
        return False

def start_websocket_server():
    """Start the WebSocket server"""
    print_info("Starting WebSocket server...")
    
    if not os.path.exists(WS_SERVER_SCRIPT):
        print_error(f"{WS_SERVER_SCRIPT} not found")
        return None
    
    try:
        # Start the WebSocket server in a subprocess
        process = subprocess.Popen(
            [sys.executable, WS_SERVER_SCRIPT],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True
        )
        
        # Wait a bit for it to start
        time.sleep(2)
        
        # Check if it's still running
        if process.poll() is None:
            print_success("WebSocket server started (PID: {})".format(process.pid))
            return process
        else:
            stdout, stderr = process.communicate()
            print_error("WebSocket server failed to start")
            if stderr:
                print(f"Error: {stderr}")
            return None
            
    except Exception as e:
        print_error(f"Failed to start WebSocket server: {e}")
        return None

def open_dashboard():
    """Open the dashboard in the default browser"""
    print_info(f"Opening dashboard at {DASHBOARD_URL}...")
    
    try:
        webbrowser.open(DASHBOARD_URL)
        print_success("Dashboard opened in browser")
        return True
    except Exception as e:
        print_error(f"Failed to open browser: {e}")
        print_info(f"Please manually open: {DASHBOARD_URL}")
        return False

def print_instructions():
    """Print usage instructions"""
    print(f"\n{Colors.OKBLUE}{Colors.BOLD}Dashboard is now running!{Colors.ENDC}\n")
    print(f"  Dashboard URL: {Colors.BOLD}{DASHBOARD_URL}{Colors.ENDC}")
    print(f"  Gateway API:   {Colors.BOLD}{GATEWAY_METRICS_URL}{Colors.ENDC}")
    print(f"  WebSocket:     {Colors.BOLD}ws://localhost:8081{Colors.ENDC}\n")
    
    print(f"{Colors.OKCYAN}To generate test traffic:{Colors.ENDC}")
    print(f"  cd ../scripts")
    print(f"  python test_gateway.py\n")
    
    print(f"{Colors.WARNING}Press Ctrl+C to stop all services{Colors.ENDC}\n")

def main():
    """Main demo script"""
    print_header("Load Balancer Dashboard Demo")
    
    # Track processes for cleanup
    ws_process = None
    
    try:
        # Step 1: Check dependencies
        check_dependencies()
        print()
        
        # Step 2: Check if gateway is running
        gateway_running = check_gateway()
        print()
        
        if not gateway_running:
            print_warning("Gateway is not running!")
            print_info("Please start the gateway first:")
            print(f"  cd ../build")
            print(f"  ./gateway_app  (Linux/Mac)")
            print(f"  .\\gateway_app.exe  (Windows)")
            print()
            
            response = input(f"{Colors.OKCYAN}Do you want to continue anyway? (y/n): {Colors.ENDC}")
            if response.lower() != 'y':
                print_info("Exiting...")
                return 1
            print()
        
        # Step 3: Start WebSocket server
        ws_process = start_websocket_server()
        if not ws_process:
            print_error("Failed to start WebSocket server")
            return 1
        print()
        
        # Step 4: Open dashboard
        time.sleep(1)  # Give servers time to fully start
        open_dashboard()
        print()
        
        # Step 5: Print instructions
        print_instructions()
        
        # Keep running until interrupted
        try:
            while True:
                time.sleep(1)
        except KeyboardInterrupt:
            print(f"\n\n{Colors.WARNING}Shutting down...{Colors.ENDC}")
    
    finally:
        # Cleanup
        if ws_process:
            print_info("Stopping WebSocket server...")
            ws_process.terminate()
            try:
                ws_process.wait(timeout=5)
                print_success("WebSocket server stopped")
            except subprocess.TimeoutExpired:
                ws_process.kill()
                print_warning("WebSocket server force killed")
        
        print(f"\n{Colors.OKGREEN}Dashboard demo stopped{Colors.ENDC}\n")
    
    return 0

if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as e:
        print_error(f"Unexpected error: {e}")
        sys.exit(1)

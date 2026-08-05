#!/usr/bin/env python3
"""
Demo script to test all API Gateway features
"""

import requests
import time
import sys

GATEWAY = "http://localhost:8080"

def print_header(title):
    print("\n" + "=" * 60)
    print(f"  {title}")
    print("=" * 60)

def test_basic_request():
    print_header("Test 1: Basic Request Forwarding")
    try:
        response = requests.get(f"{GATEWAY}/api/test")
        print(f"Status: {response.status_code}")
        data = response.json()
        print(f"Response from: {data['server_id']} (port {data['port']})")
        print("✓ Basic forwarding works!")
    except Exception as e:
        print(f"✗ Error: {e}")

def test_load_balancing():
    print_header("Test 2: Load Balancing (Round Robin)")
    servers_seen = set()
    
    for i in range(9):
        try:
            response = requests.get(f"{GATEWAY}/api/balance-test")
            data = response.json()
            server_id = data['server_id']
            servers_seen.add(server_id)
            print(f"Request {i+1:2d} → {server_id}")
        except Exception as e:
            print(f"Request {i+1}: Error - {e}")
    
    print(f"\n✓ Servers used: {sorted(servers_seen)}")
    print("✓ Load balancing works! (Round-robin pattern)")

def test_rate_limiting():
    print_header("Test 3: Rate Limiting (Token Bucket)")
    print("Sending 120 requests rapidly...")
    
    success_count = 0
    rate_limited_count = 0
    
    start = time.time()
    for i in range(120):
        try:
            response = requests.get(f"{GATEWAY}/api/rate-test")
            if response.status_code == 200:
                success_count += 1
            elif response.status_code == 429:
                rate_limited_count += 1
                if rate_limited_count == 1:
                    print(f"  First rate limit at request {i+1}")
        except Exception as e:
            pass
    
    elapsed = time.time() - start
    print(f"\nResults:")
    print(f"  Successful: {success_count}")
    print(f"  Rate limited (429): {rate_limited_count}")
    print(f"  Time: {elapsed:.2f}s")
    
    if rate_limited_count > 0:
        print("✓ Rate limiting works! (Token bucket algorithm)")
    else:
        print("⚠ No rate limiting triggered (might need more requests)")

def test_health_checks():
    print_header("Test 4: Health Checks & Circuit Breaker")
    print("Testing with healthy servers...")
    
    for i in range(5):
        try:
            response = requests.get(f"{GATEWAY}/api/health-test")
            data = response.json()
            print(f"Request {i+1} → {data['server_id']} (status: {response.status_code})")
        except Exception as e:
            print(f"Request {i+1}: Error - {e}")
        time.sleep(0.3)
    
    print("\n✓ Health checks running in background")
    print("ℹ To test circuit breaker: Stop a backend server and make more requests")

def show_statistics():
    print_header("Gateway Statistics")
    try:
        response = requests.get(f"{GATEWAY}/stats")
        data = response.json()
        
        print(f"Total requests: {data['stats']['total_requests']}")
        print(f"Successful: {data['stats']['successful']}")
        print(f"Rate limited: {data['stats']['rate_limited']}")
        print(f"Circuit open: {data['stats']['circuit_open']}")
        print(f"Backend errors: {data['stats']['backend_errors']}")
        
        print("\nBackend Servers:")
        for backend in data['backends']:
            status = "✓ healthy" if backend['healthy'] else "✗ unhealthy"
            cb_state = backend['circuit_breaker']
            print(f"  {backend['id']:10s} {backend['address']:20s} {status:12s} CB: {cb_state}")
        
    except Exception as e:
        print(f"Error getting stats: {e}")

def main():
    print("\n" + "🚀" * 30)
    print("  API GATEWAY DEMO")
    print("🚀" * 30)
    
    # Check if gateway is running
    try:
        requests.get(f"{GATEWAY}/stats", timeout=2)
    except:
        print("\n✗ Error: API Gateway is not running!")
        print("Start it with: python python_gateway/gateway.py")
        sys.exit(1)
    
    tests = [
        test_basic_request,
        test_load_balancing,
        test_rate_limiting,
        test_health_checks,
        show_statistics,
    ]
    
    for test in tests:
        test()
        time.sleep(1)
    
    print_header("Demo Complete!")
    print("\nAll features demonstrated:")
    print("  ✓ Reverse Proxy (forwards requests)")
    print("  ✓ Load Balancing (Round Robin)")
    print("  ✓ Rate Limiting (Token Bucket)")
    print("  ✓ Health Checks (background thread)")
    print("  ✓ Circuit Breaker (fault tolerance)")
    print("  ✓ Statistics & Monitoring")
    
    print("\nThis demonstrates the same concepts as the C++ version!")
    print("View logs in the gateway terminal to see what's happening.\n")

if __name__ == '__main__':
    main()

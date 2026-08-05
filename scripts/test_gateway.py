#!/usr/bin/env python3
"""
Simple test script for the API Gateway
"""

import requests
import time
import sys
from concurrent.futures import ThreadPoolExecutor, as_completed

GATEWAY_URL = "http://localhost:8080"

def test_basic_request():
    """Test basic request forwarding"""
    print("\n=== Test 1: Basic Request ===")
    try:
        response = requests.get(f"{GATEWAY_URL}/api/test")
        print(f"Status: {response.status_code}")
        print(f"Response: {response.json()}")
        return response.status_code == 200
    except Exception as e:
        print(f"Error: {e}")
        return False

def test_load_balancing():
    """Test load balancing across servers"""
    print("\n=== Test 2: Load Balancing ===")
    servers_seen = set()
    
    for i in range(6):
        try:
            response = requests.get(f"{GATEWAY_URL}/api/balance-test")
            data = response.json()
            servers_seen.add(data.get('server_id', 'unknown'))
            print(f"Request {i+1}: Handled by {data.get('server_id', 'unknown')}")
        except Exception as e:
            print(f"Request {i+1}: Error - {e}")
    
    print(f"Servers seen: {sorted(servers_seen)}")
    return len(servers_seen) >= 2

def test_rate_limiting():
    """Test rate limiting"""
    print("\n=== Test 3: Rate Limiting ===")
    success_count = 0
    rate_limited_count = 0
    
    for i in range(120):
        try:
            response = requests.get(f"{GATEWAY_URL}/api/rate-test")
            if response.status_code == 200:
                success_count += 1
            elif response.status_code == 429:
                rate_limited_count += 1
                print(f"Request {i+1}: Rate limited")
        except Exception as e:
            print(f"Request {i+1}: Error - {e}")
    
    print(f"Successful: {success_count}, Rate limited: {rate_limited_count}")
    return rate_limited_count > 0

def test_concurrent_requests():
    """Test concurrent request handling"""
    print("\n=== Test 4: Concurrent Requests ===")
    
    def make_request(i):
        try:
            response = requests.get(f"{GATEWAY_URL}/api/concurrent-test")
            return response.status_code == 200
        except:
            return False
    
    start_time = time.time()
    with ThreadPoolExecutor(max_workers=50) as executor:
        futures = [executor.submit(make_request, i) for i in range(100)]
        results = [f.result() for f in as_completed(futures)]
    
    elapsed = time.time() - start_time
    success_count = sum(results)
    
    print(f"Completed 100 concurrent requests in {elapsed:.2f}s")
    print(f"Successful: {success_count}/100")
    print(f"Throughput: {100/elapsed:.2f} req/s")
    
    return success_count >= 95

def test_health_resilience():
    """Test behavior with server failures"""
    print("\n=== Test 5: Health Check Resilience ===")
    print("Tip: Stop one backend server to see circuit breaker in action")
    
    for i in range(10):
        try:
            response = requests.get(f"{GATEWAY_URL}/api/resilience-test")
            data = response.json()
            print(f"Request {i+1}: {response.status_code} - Server: {data.get('server_id', 'unknown')}")
        except Exception as e:
            print(f"Request {i+1}: Error - {e}")
        time.sleep(0.5)
    
    return True

if __name__ == '__main__':
    print("API Gateway Test Suite")
    print("=" * 50)
    print(f"Gateway URL: {GATEWAY_URL}")
    print("\nMake sure:")
    print("1. Backend servers are running (python test_servers/start_all.py)")
    print("2. API Gateway is running")
    print("=" * 50)
    
    tests = [
        ("Basic Request", test_basic_request),
        ("Load Balancing", test_load_balancing),
        ("Rate Limiting", test_rate_limiting),
        ("Concurrent Requests", test_concurrent_requests),
        ("Health Resilience", test_health_resilience),
    ]
    
    results = {}
    for name, test_func in tests:
        try:
            results[name] = test_func()
        except Exception as e:
            print(f"Test '{name}' crashed: {e}")
            results[name] = False
    
    print("\n" + "=" * 50)
    print("Test Results:")
    print("=" * 50)
    for name, passed in results.items():
        status = "[OK] PASSED" if passed else "[FAIL] FAILED"
        print(f"{name}: {status}")
    
    passed = sum(results.values())
    total = len(results)
    print(f"\nTotal: {passed}/{total} tests passed")

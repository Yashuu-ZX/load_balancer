#!/usr/bin/env python3
"""
Python implementation of the API Gateway
Demonstrates the same concepts as the C++ version
"""

from http.server import HTTPServer, BaseHTTPRequestHandler
import requests
import time
import json
import threading
from collections import defaultdict
from datetime import datetime
import itertools

# Configuration
CONFIG = {
    'gateway_host': '0.0.0.0',
    'gateway_port': 8080,
    'backend_servers': [
        {'id': 'server1', 'host': '127.0.0.1', 'port': 5001, 'weight': 1, 'healthy': True},
        {'id': 'server2', 'host': '127.0.0.1', 'port': 5002, 'weight': 1, 'healthy': True},
        {'id': 'server3', 'host': '127.0.0.1', 'port': 5003, 'weight': 1, 'healthy': True},
    ],
    'rate_limit': {
        'enabled': True,
        'requests_per_second': 100,
        'burst_size': 150,
    },
    'circuit_breaker': {
        'enabled': True,
        'failure_threshold': 5,
        'success_threshold': 2,
        'timeout_seconds': 30,
    },
    'health_check': {
        'enabled': True,
        'interval_seconds': 5,
        'timeout_seconds': 2,
    }
}

# Global state
round_robin_counter = itertools.count()
rate_limiter_buckets = defaultdict(lambda: {'tokens': CONFIG['rate_limit']['burst_size'], 
                                             'last_refill': time.time()})
circuit_breakers = defaultdict(lambda: {'state': 'CLOSED', 'failures': 0, 
                                        'successes': 0, 'open_time': None})
stats = {'total_requests': 0, 'successful': 0, 'rate_limited': 0, 
         'circuit_open': 0, 'backend_errors': 0}
server_stats = defaultdict(lambda: {'request_count': 0, 'failure_count': 0, 'response_times': []})
metrics_history = {'request_rates': [], 'response_times': [], 'last_update': time.time()}
lock = threading.Lock()


class TokenBucket:
    """Token bucket for rate limiting"""
    @staticmethod
    def try_consume(client_ip):
        if not CONFIG['rate_limit']['enabled']:
            return True
        
        with lock:
            bucket = rate_limiter_buckets[client_ip]
            now = time.time()
            elapsed = now - bucket['last_refill']
            
            # Refill tokens
            tokens_to_add = elapsed * CONFIG['rate_limit']['requests_per_second']
            bucket['tokens'] = min(CONFIG['rate_limit']['burst_size'], 
                                  bucket['tokens'] + tokens_to_add)
            bucket['last_refill'] = now
            
            # Try to consume
            if bucket['tokens'] >= 1:
                bucket['tokens'] -= 1
                return True
            return False


class CircuitBreaker:
    """Circuit breaker pattern implementation"""
    STATES = ['CLOSED', 'OPEN', 'HALF_OPEN']
    
    @staticmethod
    def allow_request(server_id):
        if not CONFIG['circuit_breaker']['enabled']:
            return True
        
        with lock:
            cb = circuit_breakers[server_id]
            
            if cb['state'] == 'CLOSED':
                return True
            elif cb['state'] == 'OPEN':
                # Check if timeout has passed
                if time.time() - cb['open_time'] >= CONFIG['circuit_breaker']['timeout_seconds']:
                    cb['state'] = 'HALF_OPEN'
                    cb['successes'] = 0
                    print(f"[CircuitBreaker] {server_id}: OPEN -> HALF_OPEN")
                    return True
                return False
            elif cb['state'] == 'HALF_OPEN':
                return True
    
    @staticmethod
    def record_success(server_id):
        if not CONFIG['circuit_breaker']['enabled']:
            return
        
        with lock:
            cb = circuit_breakers[server_id]
            
            if cb['state'] == 'HALF_OPEN':
                cb['successes'] += 1
                if cb['successes'] >= CONFIG['circuit_breaker']['success_threshold']:
                    cb['state'] = 'CLOSED'
                    cb['failures'] = 0
                    print(f"[CircuitBreaker] {server_id}: HALF_OPEN -> CLOSED")
            elif cb['state'] == 'CLOSED':
                cb['failures'] = 0
    
    @staticmethod
    def record_failure(server_id):
        if not CONFIG['circuit_breaker']['enabled']:
            return
        
        with lock:
            cb = circuit_breakers[server_id]
            cb['failures'] += 1
            
            if cb['state'] == 'HALF_OPEN':
                cb['state'] = 'OPEN'
                cb['open_time'] = time.time()
                print(f"[CircuitBreaker] {server_id}: HALF_OPEN -> OPEN (failure)")
            elif cb['state'] == 'CLOSED' and cb['failures'] >= CONFIG['circuit_breaker']['failure_threshold']:
                cb['state'] = 'OPEN'
                cb['open_time'] = time.time()
                print(f"[CircuitBreaker] {server_id}: CLOSED -> OPEN ({cb['failures']} failures)")


class LoadBalancer:
    """Round-robin load balancer"""
    @staticmethod
    def select_server():
        healthy_servers = [s for s in CONFIG['backend_servers'] if s['healthy']]
        
        if not healthy_servers:
            return None
        
        # Round-robin selection
        index = next(round_robin_counter) % len(healthy_servers)
        return healthy_servers[index]


class HealthChecker:
    """Background health checker"""
    @staticmethod
    def check_server_health(server):
        try:
            url = f"http://{server['host']}:{server['port']}/health"
            response = requests.get(url, timeout=CONFIG['health_check']['timeout_seconds'])
            return response.status_code == 200
        except:
            return False
    
    @staticmethod
    def health_check_loop():
        while True:
            for server in CONFIG['backend_servers']:
                is_healthy = HealthChecker.check_server_health(server)
                
                if is_healthy != server['healthy']:
                    server['healthy'] = is_healthy
                    status = "healthy" if is_healthy else "unhealthy"
                    print(f"[HealthChecker] {server['id']} is now {status}")
            
            time.sleep(CONFIG['health_check']['interval_seconds'])


class GatewayHandler(BaseHTTPRequestHandler):
    """API Gateway request handler"""
    
    def do_GET(self):
        self.handle_request()
    
    def do_POST(self):
        self.handle_request()
    
    def handle_request(self):
        start_time = time.time()
        stats['total_requests'] += 1
        client_ip = self.client_address[0]
        
        # Log request
        print(f"[{datetime.now().strftime('%H:%M:%S')}] {self.command} {self.path} from {client_ip}")
        
        # Serve static files for dashboard
        if self.path == '/' or self.path == '/index.html':
            self.serve_static_file('frontend/index.html', 'text/html')
            return
        elif self.path == '/style.css':
            self.serve_static_file('frontend/style.css', 'text/css')
            return
        elif self.path == '/app.js':
            self.serve_static_file('frontend/app.js', 'application/javascript')
            return
        elif self.path == '/observability.html':
            self.serve_static_file('frontend/observability.html', 'text/html')
            return
        elif self.path == '/observability.css':
            self.serve_static_file('frontend/observability.css', 'text/css')
            return
        elif self.path == '/observability.js':
            self.serve_static_file('frontend/observability.js', 'application/javascript')
            return
        
        # API endpoints
        if self.path == '/api/metrics':
            self.send_metrics()
            return
        elif self.path == '/api/config/algorithm' and self.command == 'POST':
            content_length = int(self.headers.get('Content-Length', 0))
            if content_length > 0:
                body = self.rfile.read(content_length).decode('utf-8')
                print(f"[{datetime.now().strftime('%H:%M:%S')}] Changed algorithm to {body}")
                # Python mock only has round robin, so we just log it to pretend
            
            self.send_response(200)
            self.send_header('Content-Type', 'application/json')
            self.send_header('Access-Control-Allow-Origin', '*')
            self.end_headers()
            self.wfile.write(b'{"status":"success"}')
            return
        elif self.path == '/api/config/server' and self.command == 'POST':
            content_length = int(self.headers.get('Content-Length', 0))
            if content_length > 0:
                body = self.rfile.read(content_length).decode('utf-8')
                print(f"[{datetime.now().strftime('%H:%M:%S')}] Server toggled: {body}")
                
                # Parse basic json like {"id":"1","healthy":false}
                server_id = "1"
                if '"id":"2"' in body: server_id = "2"
                if '"id":"3"' in body: server_id = "3"
                if '"id":"4"' in body: server_id = "4"
                
                is_healthy = "false" not in body
                
                for s in CONFIG['backend_servers']:
                    if s['id'] == f"server-{server_id}":
                        s['healthy'] = is_healthy
                        break
            
            self.send_response(200)
            self.send_header('Content-Type', 'application/json')
            self.send_header('Access-Control-Allow-Origin', '*')
            self.end_headers()
            self.wfile.write(b'{"status":"success"}')
            return
        elif self.path == '/stats':
            self.send_stats()
            return
        
        # Check rate limit
        if not TokenBucket.try_consume(client_ip):
            stats['rate_limited'] += 1
            self.send_error_response(429, "Too Many Requests - Rate limit exceeded")
            print(f"  -> 429 Rate Limited")
            return
        
        # Select backend server
        server = LoadBalancer.select_server()
        if not server:
            self.send_error_response(503, "Service Unavailable - No healthy servers")
            print(f"  -> 503 No servers available")
            return
        
        # Check circuit breaker
        if not CircuitBreaker.allow_request(server['id']):
            stats['circuit_open'] += 1
            self.send_error_response(503, f"Service Unavailable - Circuit breaker OPEN for {server['id']}")
            print(f"  -> 503 Circuit breaker OPEN for {server['id']}")
            return
        
        # Forward request to backend
        try:
            url = f"http://{server['host']}:{server['port']}{self.path}"
            
            # Get request body if present
            content_length = int(self.headers.get('Content-Length', 0))
            body = self.rfile.read(content_length) if content_length > 0 else None
            
            # Forward request
            response = requests.request(
                method=self.command,
                url=url,
                data=body,
                headers=dict(self.headers),
                timeout=5
            )
            
            # Record timing
            duration_ms = (time.time() - start_time) * 1000
            server_stats[server['id']]['request_count'] += 1
            server_stats[server['id']]['response_times'].append(duration_ms)
            if len(server_stats[server['id']]['response_times']) > 100:
                server_stats[server['id']]['response_times'].pop(0)
            
            # Check response status
            if response.status_code >= 500:
                CircuitBreaker.record_failure(server['id'])
                stats['backend_errors'] += 1
                server_stats[server['id']]['failure_count'] += 1
            else:
                CircuitBreaker.record_success(server['id'])
                stats['successful'] += 1
            
            # Send response to client
            self.send_response(response.status_code)
            for header, value in response.headers.items():
                if header.lower() not in ['connection', 'transfer-encoding']:
                    self.send_header(header, value)
            self.end_headers()
            self.wfile.write(response.content)
            
            print(f"  -> {response.status_code} via {server['id']} ({duration_ms:.0f}ms)")
            
        except Exception as e:
            CircuitBreaker.record_failure(server['id'])
            stats['backend_errors'] += 1
            server_stats[server['id']]['failure_count'] += 1
            self.send_error_response(504, f"Gateway Timeout - {str(e)}")
            print(f"  -> 504 Error: {e}")
    
    def send_error_response(self, code, message):
        self.send_response(code)
        self.send_header('Content-Type', 'text/plain')
        self.end_headers()
        self.wfile.write(message.encode())
    
    def serve_static_file(self, filepath, content_type):
        """Serve static files for the dashboard"""
        try:
            with open(filepath, 'r', encoding='utf-8') as f:
                content = f.read()
            self.send_response(200)
            self.send_header('Content-Type', content_type)
            self.send_header('Access-Control-Allow-Origin', '*')
            self.end_headers()
            self.wfile.write(content.encode('utf-8'))
        except FileNotFoundError:
            self.send_error_response(404, "File not found")
    
    def send_metrics(self):
        """Send metrics in the format expected by the dashboard"""
        # Calculate averages
        total_response_time = sum(
            sum(server_stats[s['id']]['response_times']) 
            for s in CONFIG['backend_servers']
        )
        total_requests_with_timing = sum(
            len(server_stats[s['id']]['response_times']) 
            for s in CONFIG['backend_servers']
        )
        avg_response_time = (total_response_time / total_requests_with_timing) if total_requests_with_timing > 0 else 0
        
        # Update history
        now = time.time()
        if now - metrics_history['last_update'] >= 1:
            metrics_history['request_rates'].append(stats['successful'] / max(1, now - metrics_history['last_update']))
            metrics_history['response_times'].append(avg_response_time)
            if len(metrics_history['request_rates']) > 60:
                metrics_history['request_rates'].pop(0)
                metrics_history['response_times'].pop(0)
            metrics_history['last_update'] = now
        
        response = {
            'total_requests': stats['total_requests'],
            'successful_requests': stats['successful'],
            'failed_requests': stats['backend_errors'] + stats['rate_limited'] + stats['circuit_open'],
            'avg_response_time': avg_response_time,
            'request_rate_history': metrics_history['request_rates'],
            'response_time_history': metrics_history['response_times'],
            'servers': [
                {
                    'url': f"http://{s['host']}:{s['port']}",
                    'healthy': s['healthy'],
                    'request_count': server_stats[s['id']]['request_count'],
                    'failure_count': server_stats[s['id']]['failure_count'],
                    'avg_response_time': (
                        sum(server_stats[s['id']]['response_times']) / len(server_stats[s['id']]['response_times'])
                        if server_stats[s['id']]['response_times'] else 0
                    ),
                    'circuit_open': circuit_breakers[s['id']]['state'] == 'OPEN'
                }
                for s in CONFIG['backend_servers']
            ],
            'rate_limiter_active': CONFIG['rate_limit']['enabled'],
            'health_checker_active': CONFIG['health_check']['enabled'],
            'algorithm': 'Round Robin'
        }
        
        self.send_response(200)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Access-Control-Allow-Origin', '*')
        self.end_headers()
        self.wfile.write(json.dumps(response).encode())
    
    def send_stats(self):
        """Send gateway statistics"""
        response = {
            'gateway': 'API Gateway (Python Demo)',
            'stats': stats,
            'backends': [
                {
                    'id': s['id'],
                    'address': f"{s['host']}:{s['port']}",
                    'healthy': s['healthy'],
                    'circuit_breaker': circuit_breakers[s['id']]['state']
                }
                for s in CONFIG['backend_servers']
            ],
            'timestamp': datetime.now().isoformat()
        }
        
        self.send_response(200)
        self.send_header('Content-Type', 'application/json')
        self.end_headers()
        self.wfile.write(json.dumps(response, indent=2).encode())
    
    def log_message(self, format, *args):
        # Suppress default logging
        pass


def main():
    print("=" * 60)
    print("  API Gateway (Python Demo Version)")
    print("=" * 60)
    print(f"Gateway: http://{CONFIG['gateway_host']}:{CONFIG['gateway_port']}")
    print(f"Backend servers: {len(CONFIG['backend_servers'])}")
    print(f"Rate limit: {CONFIG['rate_limit']['requests_per_second']} req/s")
    print(f"Circuit breaker: {'enabled' if CONFIG['circuit_breaker']['enabled'] else 'disabled'}")
    print(f"Health checks: {'enabled' if CONFIG['health_check']['enabled'] else 'disabled'}")
    print("=" * 60)
    print("\nEndpoints:")
    print("  /api/*         - Proxied to backend servers")
    print("  /stats         - Gateway statistics")
    print("\nPress Ctrl+C to stop\n")
    
    # Start health checker thread
    if CONFIG['health_check']['enabled']:
        health_thread = threading.Thread(target=HealthChecker.health_check_loop, daemon=True)
        health_thread.start()
        print("[HealthChecker] Started background health checks\n")
    
    # Start gateway server
    server = HTTPServer((CONFIG['gateway_host'], CONFIG['gateway_port']), GatewayHandler)
    
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\n\nShutting down gateway...")
        server.shutdown()
        print("Gateway stopped")


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
"""
Simple HTTP server to serve the dashboard and provide mock metrics
"""

from http.server import HTTPServer, SimpleHTTPRequestHandler
import json
import random
import time
from datetime import datetime

class DashboardHandler(SimpleHTTPRequestHandler):
    def do_GET(self):
        if self.path == '/' or self.path == '/index.html':
            self.send_file('frontend/index.html', 'text/html')
        elif self.path == '/style.css':
            self.send_file('frontend/style.css', 'text/css')
        elif self.path == '/app.js':
            self.send_file('frontend/app.js', 'application/javascript')
        elif self.path == '/api/metrics':
            self.send_metrics()
        elif self.path.startswith('/api/'):
            # Handle any API endpoint for testing
            self.send_api_response()
        else:
            self.send_error(404)
    
    def send_file(self, filepath, content_type):
        try:
            with open(filepath, 'r', encoding='utf-8') as f:
                content = f.read()
            
            self.send_response(200)
            self.send_header('Content-Type', content_type)
            self.send_header('Access-Control-Allow-Origin', '*')
            self.end_headers()
            self.wfile.write(content.encode('utf-8'))
        except FileNotFoundError:
            self.send_error(404)
    
    def send_metrics(self):
        # Generate mock metrics
        metrics = {
            'total_requests': random.randint(100, 1000),
            'successful_requests': random.randint(90, 950),
            'failed_requests': random.randint(5, 50),
            'avg_response_time': round(random.uniform(10, 100), 2),
            'request_rate_history': [random.uniform(0, 20) for _ in range(20)],
            'response_time_history': [random.uniform(20, 80) for _ in range(20)],
            'servers': [
                {
                    'url': 'http://127.0.0.1:5001',
                    'healthy': True,
                    'request_count': random.randint(30, 100),
                    'failure_count': random.randint(0, 5),
                    'avg_response_time': round(random.uniform(20, 60), 2),
                    'circuit_open': False
                },
                {
                    'url': 'http://127.0.0.1:5002',
                    'healthy': True,
                    'request_count': random.randint(30, 100),
                    'failure_count': random.randint(0, 5),
                    'avg_response_time': round(random.uniform(20, 60), 2),
                    'circuit_open': False
                },
                {
                    'url': 'http://127.0.0.1:5003',
                    'healthy': True,
                    'request_count': random.randint(30, 100),
                    'failure_count': random.randint(0, 5),
                    'avg_response_time': round(random.uniform(20, 60), 2),
                    'circuit_open': False
                }
            ],
            'rate_limiter_active': True,
            'health_checker_active': True,
            'algorithm': 'Round Robin'
        }
        
        self.send_response(200)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Access-Control-Allow-Origin', '*')
        self.end_headers()
        self.wfile.write(json.dumps(metrics).encode('utf-8'))
    
    def send_api_response(self):
        # Handle generic API requests for testing
        response = {
            'status': 'success',
            'path': self.path,
            'timestamp': datetime.now().isoformat(),
            'server': 'mock-server',
            'message': f'Response from dashboard server for {self.path}'
        }
        
        self.send_response(200)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Access-Control-Allow-Origin', '*')
        self.end_headers()
        self.wfile.write(json.dumps(response).encode('utf-8'))
    
    def log_message(self, format, *args):
        # Log requests
        print(f"[{datetime.now().strftime('%H:%M:%S')}] {args[0]}")

def main():
    PORT = 8080
    print("=" * 60)
    print("  Dashboard Server Starting")
    print("=" * 60)
    print(f"  URL: http://localhost:{PORT}/")
    print(f"  API: http://localhost:{PORT}/api/metrics")
    print("=" * 60)
    print("\nPress Ctrl+C to stop\n")
    
    server = HTTPServer(('0.0.0.0', PORT), DashboardHandler)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\n\nShutting down...")
        server.shutdown()

if __name__ == '__main__':
    main()

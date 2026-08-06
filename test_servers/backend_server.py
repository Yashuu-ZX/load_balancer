#!/usr/bin/env python3
"""
Simple HTTP backend server for testing the API Gateway
"""

from http.server import HTTPServer, BaseHTTPRequestHandler
import json
import sys
import time
import random
from datetime import datetime

class BackendHandler(BaseHTTPRequestHandler):
    def do_GET(self):
        # Health check endpoint
        if self.path == '/health':
            self.send_response(200)
            self.send_header('Content-Type', 'text/plain')
            self.end_headers()
            self.wfile.write(b'OK')
            return
        
        # Simulate processing time
        time.sleep(random.uniform(0.01, 0.1))
        
        # Regular response
        response_data = {
            'server_id': SERVER_ID,
            'port': PORT,
            'path': self.path,
            'timestamp': datetime.now().isoformat(),
            'message': f'Response from {SERVER_ID}'
        }
        
        body_bytes = json.dumps(response_data, indent=2).encode()
        self.send_response(200)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(body_bytes)))
        self.end_headers()
        self.wfile.write(body_bytes)
    
    def do_POST(self):
        content_length = int(self.headers.get('Content-Length', 0))
        body = self.rfile.read(content_length)
        
        time.sleep(random.uniform(0.01, 0.1))
        
        response_data = {
            'server_id': SERVER_ID,
            'port': PORT,
            'path': self.path,
            'received_data': body.decode('utf-8') if body else None,
            'timestamp': datetime.now().isoformat(),
            'message': f'POST processed by {SERVER_ID}'
        }
        
        body_bytes = json.dumps(response_data, indent=2).encode()
        self.send_response(200)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(body_bytes)))
        self.end_headers()
        self.wfile.write(body_bytes)
    
    def log_message(self, format, *args):
        timestamp = datetime.now().strftime('%Y-%m-%d %H:%M:%S')
        print(f"[{timestamp}] [{SERVER_ID}] {format % args}")

if __name__ == '__main__':
    if len(sys.argv) != 3:
        print("Usage: python backend_server.py <server_id> <port>")
        sys.exit(1)
    
    SERVER_ID = sys.argv[1]
    PORT = int(sys.argv[2])
    
    server = HTTPServer(('0.0.0.0', PORT), BackendHandler)
    print(f"Backend server '{SERVER_ID}' listening on port {PORT}")
    print(f"Health check: http://localhost:{PORT}/health")
    print("Press Ctrl+C to stop\n")
    
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print(f"\n{SERVER_ID} shutting down...")
        server.shutdown()

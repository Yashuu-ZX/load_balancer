#!/usr/bin/env python3
"""
Start all backend test servers
"""

import subprocess
import sys
import time
import os

SERVERS = [
    ("server1", 5001),
    ("server2", 5002),
    ("server3", 5003),
]

def start_server(server_id, port):
    script_dir = os.path.dirname(os.path.abspath(__file__))
    backend_script = os.path.join(script_dir, "backend_server.py")
    
    process = subprocess.Popen(
        [sys.executable, backend_script, server_id, str(port)],
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        bufsize=1
    )
    return process

if __name__ == '__main__':
    print("Starting backend test servers...\n")
    
    processes = []
    for server_id, port in SERVERS:
        proc = start_server(server_id, port)
        processes.append(proc)
        print(f"Started {server_id} on port {port}")
        time.sleep(0.5)
    
    print(f"\n{len(SERVERS)} backend servers are running")
    print("Press Ctrl+C to stop all servers\n")
    
    try:
        while True:
            time.sleep(1)
    except KeyboardInterrupt:
        print("\nStopping all servers...")
        for proc in processes:
            proc.terminate()
        
        for proc in processes:
            proc.wait()
        
        print("All servers stopped")

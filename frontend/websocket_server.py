import asyncio
import websockets
import json
import requests
import time
import logging

logging.basicConfig(level=logging.INFO, format='%(asctime)s - %(name)s - %(levelname)s - %(message)s')
logger = logging.getLogger('WebSocketServer')

# Connected clients
connected_clients = set()

async def fetch_metrics():
    """Poll the API Gateway for metrics every second"""
    while True:
        if connected_clients:
            try:
                # Fetch metrics from API Gateway
                response = requests.get('http://127.0.0.1:8080/api/metrics', timeout=2)
                if response.status_code == 200:
                    metrics_data = response.json()
                    
                    # Add timestamp for the frontend charts
                    metrics_data['timestamp'] = int(time.time() * 1000)
                    
                    message = json.dumps(metrics_data)
                    
                    # Broadcast to all connected clients
                    websockets.broadcast(connected_clients, message)
            except requests.exceptions.RequestException as e:
                logger.error(f"Failed to fetch metrics: {e}")
                # Broadcast empty or error state if gateway is down
                error_msg = json.dumps({'error': 'Gateway unavailable'})
                websockets.broadcast(connected_clients, error_msg)
        
        await asyncio.sleep(1)

async def handler(websocket):
    """Handle incoming WebSocket connections"""
    logger.info(f"Client connected: {websocket.remote_address}")
    connected_clients.add(websocket)
    try:
        await websocket.wait_closed()
    finally:
        logger.info(f"Client disconnected: {websocket.remote_address}")
        connected_clients.remove(websocket)

async def main():
    # Start the metrics polling loop
    asyncio.create_task(fetch_metrics())
    
    # Start the WebSocket server on port 8081
    logger.info("Starting WebSocket Server on ws://localhost:8081")
    async with websockets.serve(handler, "localhost", 8081):
        await asyncio.Future()  # run forever

if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        logger.info("WebSocket Server stopped.")

#!/usr/bin/env python3
"""
WebSocket server for real-time load balancer metrics
Bridges between the gateway's REST API and frontend WebSocket clients
"""

import asyncio
import json
import aiohttp
import websockets
from datetime import datetime
import logging

logging.basicConfig(
    level=logging.INFO,
    format='%(asctime)s - %(levelname)s - %(message)s'
)
logger = logging.getLogger(__name__)

# Configuration
GATEWAY_URL = "http://localhost:8080/api/metrics"
WS_HOST = "0.0.0.0"
WS_PORT = 8081
UPDATE_INTERVAL = 1  # seconds

# Connected clients
connected_clients = set()

async def fetch_metrics():
    """Fetch metrics from the gateway API"""
    try:
        async with aiohttp.ClientSession() as session:
            async with session.get(GATEWAY_URL, timeout=aiohttp.ClientTimeout(total=2)) as response:
                if response.status == 200:
                    data = await response.json()
                    return data
                else:
                    logger.warning(f"Gateway returned status {response.status}")
                    return None
    except aiohttp.ClientError as e:
        logger.debug(f"Failed to fetch metrics: {e}")
        return None
    except asyncio.TimeoutError:
        logger.debug("Timeout fetching metrics")
        return None
    except Exception as e:
        logger.error(f"Unexpected error fetching metrics: {e}")
        return None

async def broadcast_metrics():
    """Periodically fetch and broadcast metrics to all connected clients"""
    logger.info("Starting metrics broadcast loop")
    
    while True:
        try:
            if connected_clients:
                metrics = await fetch_metrics()
                
                if metrics:
                    # Add timestamp and type
                    message = {
                        "type": "metrics",
                        "timestamp": datetime.now().isoformat(),
                        **metrics
                    }
                    
                    # Broadcast to all connected clients
                    if connected_clients:
                        await asyncio.gather(
                            *[client.send(json.dumps(message)) for client in connected_clients],
                            return_exceptions=True
                        )
                        logger.debug(f"Broadcasted metrics to {len(connected_clients)} clients")
            
            await asyncio.sleep(UPDATE_INTERVAL)
            
        except Exception as e:
            logger.error(f"Error in broadcast loop: {e}")
            await asyncio.sleep(UPDATE_INTERVAL)

async def handle_client(websocket, path):
    """Handle a WebSocket client connection"""
    client_addr = f"{websocket.remote_address[0]}:{websocket.remote_address[1]}"
    logger.info(f"New client connected: {client_addr}")
    
    # Register client
    connected_clients.add(websocket)
    
    try:
        # Send initial metrics immediately
        metrics = await fetch_metrics()
        if metrics:
            message = {
                "type": "metrics",
                "timestamp": datetime.now().isoformat(),
                **metrics
            }
            await websocket.send(json.dumps(message))
        
        # Keep connection alive and handle incoming messages
        async for message in websocket:
            try:
                data = json.loads(message)
                logger.debug(f"Received message from {client_addr}: {data}")
                
                # Handle ping/pong
                if data.get("type") == "ping":
                    await websocket.send(json.dumps({"type": "pong"}))
                
                # Handle metrics request
                elif data.get("type") == "request_metrics":
                    metrics = await fetch_metrics()
                    if metrics:
                        response = {
                            "type": "metrics",
                            "timestamp": datetime.now().isoformat(),
                            **metrics
                        }
                        await websocket.send(json.dumps(response))
                        
            except json.JSONDecodeError:
                logger.warning(f"Invalid JSON from {client_addr}")
            except Exception as e:
                logger.error(f"Error handling message from {client_addr}: {e}")
                
    except websockets.exceptions.ConnectionClosed:
        logger.info(f"Client disconnected: {client_addr}")
    except Exception as e:
        logger.error(f"Error handling client {client_addr}: {e}")
    finally:
        # Unregister client
        connected_clients.discard(websocket)
        logger.info(f"Client removed: {client_addr} (Total clients: {len(connected_clients)})")

async def main():
    """Start the WebSocket server"""
    logger.info(f"Starting WebSocket server on {WS_HOST}:{WS_PORT}")
    
    # Start broadcast task
    broadcast_task = asyncio.create_task(broadcast_metrics())
    
    # Start WebSocket server
    async with websockets.serve(handle_client, WS_HOST, WS_PORT):
        logger.info(f"WebSocket server running on ws://{WS_HOST}:{WS_PORT}")
        logger.info(f"Fetching metrics from {GATEWAY_URL}")
        logger.info("Waiting for clients...")
        
        # Run forever
        await asyncio.Future()  # Run forever

if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        logger.info("Server stopped by user")
    except Exception as e:
        logger.error(f"Server error: {e}")

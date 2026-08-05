#!/bin/bash

# API Gateway Benchmark Script
# Uses Apache Bench (ab) or wrk for load testing

GATEWAY_URL="http://localhost:8080"
DURATION=30
CONNECTIONS=100

echo "=========================================="
echo "API Gateway Load Test"
echo "=========================================="
echo "Gateway: $GATEWAY_URL"
echo "Duration: ${DURATION}s"
echo "Concurrent connections: $CONNECTIONS"
echo "=========================================="
echo ""

# Check if wrk is available
if command -v wrk &> /dev/null; then
    echo "Using wrk for benchmarking..."
    wrk -t4 -c$CONNECTIONS -d${DURATION}s $GATEWAY_URL/api/benchmark
elif command -v ab &> /dev/null; then
    echo "Using Apache Bench (ab) for benchmarking..."
    REQUESTS=$((DURATION * 1000))
    ab -n $REQUESTS -c $CONNECTIONS $GATEWAY_URL/api/benchmark
else
    echo "Error: Neither wrk nor ab (Apache Bench) found"
    echo "Install one of them:"
    echo "  Ubuntu/Debian: sudo apt-get install apache2-utils"
    echo "  macOS: brew install wrk"
    echo "  Windows: Use WSL or download ab from Apache"
    exit 1
fi

echo ""
echo "=========================================="
echo "Benchmark complete!"
echo "=========================================="

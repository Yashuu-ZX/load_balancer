// Configuration
const CONFIG = {
    apiUrl: 'http://localhost:8080',
    wsUrl: 'ws://localhost:8081',
    updateInterval: 2000,
    maxLogEntries: 50,
    maxDataPoints: 20
};

// Global state
let ws = null;
let reconnectTimeout = null;
let charts = {};
let requestHistory = [];
let metricsData = {
    timestamps: [],
    requestRates: [],
    responseTimes: [],
    loadDistribution: {}
};
let trafficGenerator = {
    running: false,
    intervalId: null,
    generated: 0,
    total: 0
};
let logsPaused = false;

// Initialize dashboard
document.addEventListener('DOMContentLoaded', () => {
    initializeCharts();
    connectWebSocket();
    fetchMetrics();
    setInterval(fetchMetrics, CONFIG.updateInterval);
    setupEventListeners();
});

// WebSocket connection
function connectWebSocket() {
    try {
        ws = new WebSocket(CONFIG.wsUrl);

        ws.onopen = () => {
            console.log('WebSocket connected');
            updateConnectionStatus('connected');
        };

        ws.onmessage = (event) => {
            try {
                const data = JSON.parse(event.data);
                handleWebSocketMessage(data);
            } catch (e) {
                console.error('Failed to parse WebSocket message:', e);
            }
        };

        ws.onerror = (error) => {
            console.error('WebSocket error:', error);
            updateConnectionStatus('disconnected');
        };

        ws.onclose = () => {
            console.log('WebSocket disconnected');
            updateConnectionStatus('disconnected');
            // Attempt to reconnect after 5 seconds
            reconnectTimeout = setTimeout(connectWebSocket, 5000);
        };
    } catch (e) {
        console.error('Failed to create WebSocket:', e);
        updateConnectionStatus('disconnected');
        reconnectTimeout = setTimeout(connectWebSocket, 5000);
    }
}

function handleWebSocketMessage(data) {
    if (data.type === 'request') {
        addRequestToLog(data);
        updateMetricsFromRequest(data);
    } else if (data.type === 'metrics') {
        updateDashboard(data);
    } else if (data.type === 'server_status') {
        updateServerStatus(data.servers);
    }
}

// Fetch metrics from API
async function fetchMetrics() {
    try {
        const response = await fetch(`${CONFIG.apiUrl}/api/metrics`);
        if (!response.ok) {
            throw new Error(`HTTP error! status: ${response.status}`);
        }
        const data = await response.json();
        updateDashboard(data);
        updateConnectionStatus('connected');
    } catch (error) {
        console.error('Failed to fetch metrics:', error);
        updateConnectionStatus('disconnected');
    }
}

// Update dashboard with new data
function updateDashboard(data) {
    // Update stat cards
    document.getElementById('totalRequests').textContent = formatNumber(data.total_requests || 0);

    const successRate = data.total_requests > 0
        ? ((data.successful_requests || 0) / data.total_requests * 100).toFixed(1)
        : 0;
    document.getElementById('successRate').textContent = `${successRate}%`;

    document.getElementById('avgResponseTime').textContent =
        `${(data.avg_response_time || 0).toFixed(0)}ms`;

    const activeServers = data.servers ? data.servers.filter(s => s.healthy).length : 0;
    document.getElementById('activeServers').textContent = activeServers;

    // Update system status
    if (data.rate_limiter_active !== undefined) {
        updateStatusBadge('rateLimiterStatus', data.rate_limiter_active ? 'Active' : 'Inactive');
    }
    if (data.health_checker_active !== undefined) {
        updateStatusBadge('healthCheckerStatus', data.health_checker_active ? 'Active' : 'Inactive');
    }
    if (data.algorithm) {
        document.getElementById('loadBalancingAlgo').textContent = data.algorithm;
    }

    // Update server list
    if (data.servers) {
        updateServerStatus(data.servers);
    }

    // Update charts
    updateCharts(data);
}

function updateServerStatus(servers) {
    const serverList = document.getElementById('serverList');

    if (!servers || servers.length === 0) {
        serverList.innerHTML = '<div class="empty-state"><div class="empty-state-icon">🖥️</div><p>No servers configured</p></div>';
        return;
    }

    serverList.innerHTML = servers.map(server => {
        const statusClass = server.circuit_open ? 'circuit-open' : (server.healthy ? 'healthy' : 'unhealthy');
        const statusText = server.circuit_open ? 'Circuit Open' : (server.healthy ? 'Healthy' : 'Unhealthy');

        return `
            <div class="server-item ${statusClass}">
                <div class="server-header">
                    <span class="server-url">${server.url}</span>
                    <span class="server-status ${statusClass}">${statusText}</span>
                </div>
                <div class="server-metrics">
                    <div class="server-metric">
                        <span class="metric-label">Requests</span>
                        <span class="metric-value">${formatNumber(server.request_count || 0)}</span>
                    </div>
                    <div class="server-metric">
                        <span class="metric-label">Failures</span>
                        <span class="metric-value">${server.failure_count || 0}</span>
                    </div>
                    <div class="server-metric">
                        <span class="metric-label">Avg Time</span>
                        <span class="metric-value">${(server.avg_response_time || 0).toFixed(0)}ms</span>
                    </div>
                </div>
            </div>
        `;
    }).join('');
}

function updateMetricsFromRequest(request) {
    // Add to history
    const now = new Date().toLocaleTimeString();
    metricsData.timestamps.push(now);

    // Update request rate (requests per second estimation)
    metricsData.requestRates.push(1);

    // Update response time
    metricsData.responseTimes.push(request.duration || 0);

    // Update load distribution
    if (request.backend) {
        metricsData.loadDistribution[request.backend] =
            (metricsData.loadDistribution[request.backend] || 0) + 1;
    }

    // Keep only last N data points
    if (metricsData.timestamps.length > CONFIG.maxDataPoints) {
        metricsData.timestamps.shift();
        metricsData.requestRates.shift();
        metricsData.responseTimes.shift();
    }

    updateChartsFromHistory();
}

function updateChartsFromHistory() {
    // Update request rate chart
    if (charts.requestRate) {
        charts.requestRate.data.labels = metricsData.timestamps;
        charts.requestRate.data.datasets[0].data = metricsData.requestRates;
        charts.requestRate.update('none');
    }

    // Update response time chart
    if (charts.responseTime) {
        charts.responseTime.data.labels = metricsData.timestamps;
        charts.responseTime.data.datasets[0].data = metricsData.responseTimes;
        charts.responseTime.update('none');
    }

    // Update load distribution chart
    if (charts.loadDistribution) {
        const backends = Object.keys(metricsData.loadDistribution);
        const counts = Object.values(metricsData.loadDistribution);

        charts.loadDistribution.data.labels = backends;
        charts.loadDistribution.data.datasets[0].data = counts;
        charts.loadDistribution.update('none');
    }
}

function updateCharts(data) {
    // If we have historical data from the server, use it
    if (data.request_rate_history) {
        const history = data.request_rate_history.slice(-CONFIG.maxDataPoints);
        charts.requestRate.data.labels = history.map((_, i) => `-${history.length - i}s`);
        charts.requestRate.data.datasets[0].data = history;
        charts.requestRate.update('none');
    }

    if (data.response_time_history) {
        const history = data.response_time_history.slice(-CONFIG.maxDataPoints);
        charts.responseTime.data.labels = history.map((_, i) => `-${history.length - i}s`);
        charts.responseTime.data.datasets[0].data = history;
        charts.responseTime.update('none');
    }

    if (data.servers) {
        const labels = data.servers.map(s => s.url.replace('http://', ''));
        const counts = data.servers.map(s => s.request_count || 0);

        charts.loadDistribution.data.labels = labels;
        charts.loadDistribution.data.datasets[0].data = counts;
        charts.loadDistribution.update('none');
    }
}

function addRequestToLog(request) {
    if (logsPaused) return;

    const logEntry = document.createElement('div');
    const statusClass = getStatusClass(request.status);
    const logClass = request.status >= 200 && request.status < 300 ? 'success' : 'error';

    logEntry.className = `log-entry ${logClass}`;
    logEntry.innerHTML = `
        <span class="log-time">${new Date().toLocaleTimeString()}</span>
        <span class="log-method ${request.method}">${request.method}</span>
        <span class="log-path">${request.path}</span>
        <span class="log-status ${statusClass}">${request.status}</span>
        <span class="log-duration">${request.duration}ms</span>
    `;

    const logContainer = document.getElementById('requestLog');
    logContainer.insertBefore(logEntry, logContainer.firstChild);

    // Keep only the most recent entries
    while (logContainer.children.length > CONFIG.maxLogEntries) {
        logContainer.removeChild(logContainer.lastChild);
    }
}

function getStatusClass(status) {
    if (status >= 200 && status < 300) return 'status-2xx';
    if (status >= 400 && status < 500) return 'status-4xx';
    if (status >= 500) return 'status-5xx';
    return '';
}

// Initialize Chart.js charts
function initializeCharts() {
    const chartOptions = {
        responsive: true,
        maintainAspectRatio: true,
        plugins: {
            legend: {
                display: false
            }
        },
        scales: {
            y: {
                beginAtZero: true,
                grid: {
                    color: 'rgba(51, 65, 85, 0.5)'
                },
                ticks: {
                    color: '#94a3b8'
                }
            },
            x: {
                grid: {
                    color: 'rgba(51, 65, 85, 0.5)'
                },
                ticks: {
                    color: '#94a3b8',
                    maxRotation: 0
                }
            }
        }
    };

    // Request Rate Chart
    const requestRateCtx = document.getElementById('requestRateChart').getContext('2d');
    charts.requestRate = new Chart(requestRateCtx, {
        type: 'line',
        data: {
            labels: [],
            datasets: [{
                label: 'Requests/sec',
                data: [],
                borderColor: '#6366f1',
                backgroundColor: 'rgba(99, 102, 241, 0.1)',
                fill: true,
                tension: 0.4
            }]
        },
        options: chartOptions
    });

    // Response Time Chart
    const responseTimeCtx = document.getElementById('responseTimeChart').getContext('2d');
    charts.responseTime = new Chart(responseTimeCtx, {
        type: 'line',
        data: {
            labels: [],
            datasets: [{
                label: 'Response Time (ms)',
                data: [],
                borderColor: '#8b5cf6',
                backgroundColor: 'rgba(139, 92, 246, 0.1)',
                fill: true,
                tension: 0.4
            }]
        },
        options: chartOptions
    });

    // Load Distribution Chart
    const loadDistCtx = document.getElementById('loadDistributionChart').getContext('2d');
    charts.loadDistribution = new Chart(loadDistCtx, {
        type: 'bar',
        data: {
            labels: [],
            datasets: [{
                label: 'Requests',
                data: [],
                backgroundColor: [
                    'rgba(99, 102, 241, 0.8)',
                    'rgba(139, 92, 246, 0.8)',
                    'rgba(16, 185, 129, 0.8)',
                    'rgba(245, 158, 11, 0.8)',
                    'rgba(239, 68, 68, 0.8)'
                ],
                borderColor: [
                    '#6366f1',
                    '#8b5cf6',
                    '#10b981',
                    '#f59e0b',
                    '#ef4444'
                ],
                borderWidth: 2
            }]
        },
        options: {
            ...chartOptions,
            scales: {
                ...chartOptions.scales,
                x: {
                    ...chartOptions.scales.x,
                    ticks: {
                        ...chartOptions.scales.x.ticks,
                        maxRotation: 45,
                        minRotation: 45
                    }
                }
            }
        }
    });
}

// Helper functions
function updateConnectionStatus(status) {
    const statusIndicator = document.getElementById('statusIndicator');
    const statusText = document.getElementById('connectionStatus');

    statusIndicator.className = `status-indicator ${status}`;

    switch (status) {
        case 'connected':
            statusText.textContent = 'Connected';
            break;
        case 'disconnected':
            statusText.textContent = 'Disconnected';
            break;
        default:
            statusText.textContent = 'Connecting...';
    }
}

function updateStatusBadge(elementId, text) {
    const element = document.getElementById(elementId);
    if (element) {
        element.textContent = text;
    }
}

function formatNumber(num) {
    if (num >= 1000000) {
        return (num / 1000000).toFixed(1) + 'M';
    } else if (num >= 1000) {
        return (num / 1000).toFixed(1) + 'K';
    }
    return num.toString();
}

// Cleanup on page unload
window.addEventListener('beforeunload', () => {
    if (ws) {
        ws.close();
    }
    if (reconnectTimeout) {
        clearTimeout(reconnectTimeout);
    }
});


// Setup Event Listeners
function setupEventListeners() {
    // Traffic control slider
    const trafficRate = document.getElementById('trafficRate');
    const trafficRateValue = document.getElementById('trafficRateValue');
    trafficRate.addEventListener('input', (e) => {
        trafficRateValue.textContent = e.target.value;
    });

    // Start button
    document.getElementById('startBtn').addEventListener('click', startTrafficGenerator);

    // Stop button
    document.getElementById('stopBtn').addEventListener('click', stopTrafficGenerator);

    // Reset button
    document.getElementById('resetBtn').addEventListener('click', resetMetrics);

    // Export button
    document.getElementById('exportBtn').addEventListener('click', exportMetrics);

    // Clear logs button
    document.getElementById('clearLogsBtn').addEventListener('click', clearLogs);

    // Pause logs button
    document.getElementById('pauseLogsBtn').addEventListener('click', togglePauseLogs);

    // Refresh button
    document.getElementById('refreshBtn').addEventListener('click', () => {
        fetchMetrics();
        showNotification('Metrics refreshed', 'success');
    });
}

// Traffic Generator Functions
async function startTrafficGenerator() {
    const rate = parseInt(document.getElementById('trafficRate').value);
    const duration = parseInt(document.getElementById('trafficDuration').value);
    const endpoint = document.getElementById('trafficEndpoint').value;

    trafficGenerator.running = true;
    trafficGenerator.generated = 0;
    trafficGenerator.total = rate * duration;

    document.getElementById('startBtn').disabled = true;
    document.getElementById('stopBtn').disabled = false;

    const interval = 1000 / rate; // ms between requests

    showNotification(`Starting traffic generator: ${rate} req/s for ${duration}s`, 'success');

    trafficGenerator.intervalId = setInterval(async () => {
        if (!trafficGenerator.running || trafficGenerator.generated >= trafficGenerator.total) {
            stopTrafficGenerator();
            return;
        }

        try {
            await fetch(`${CONFIG.apiUrl}${endpoint}`);
            trafficGenerator.generated++;
            updateTrafficStats();
        } catch (error) {
            console.error('Traffic generation error:', error);
        }
    }, interval);
}

function stopTrafficGenerator() {
    trafficGenerator.running = false;
    if (trafficGenerator.intervalId) {
        clearInterval(trafficGenerator.intervalId);
        trafficGenerator.intervalId = null;
    }

    document.getElementById('startBtn').disabled = false;
    document.getElementById('stopBtn').disabled = true;

    showNotification('Traffic generator stopped', 'info');

    setTimeout(() => {
        trafficGenerator.generated = 0;
        trafficGenerator.total = 0;
        updateTrafficStats();
    }, 2000);
}

function updateTrafficStats() {
    document.getElementById('generatedRequests').textContent = trafficGenerator.generated;
    document.getElementById('remainingRequests').textContent =
        Math.max(0, trafficGenerator.total - trafficGenerator.generated);
}

async function resetMetrics() {
    if (!confirm('Are you sure you want to reset all metrics? This action cannot be undone.')) {
        return;
    }

    try {
        // Try to call a reset endpoint (if implemented)
        const response = await fetch(`${CONFIG.apiUrl}/api/reset`, {
            method: 'POST'
        });

        if (response.ok || response.status === 404) {
            // Reset local data
            metricsData = {
                timestamps: [],
                requestRates: [],
                responseTimes: [],
                loadDistribution: {}
            };

            // Clear charts
            Object.values(charts).forEach(chart => {
                chart.data.labels = [];
                chart.data.datasets.forEach(dataset => {
                    dataset.data = [];
                });
                chart.update();
            });

            // Clear logs
            clearLogs();

            showNotification('Metrics reset successfully', 'success');
        }
    } catch (error) {
        console.error('Reset error:', error);
        showNotification('Reset failed - manually clearing local data', 'warning');

        // Clear local data anyway
        metricsData = {
            timestamps: [],
            requestRates: [],
            responseTimes: [],
            loadDistribution: {}
        };
    }
}

function exportMetrics() {
    const data = {
        timestamp: new Date().toISOString(),
        stats: {
            totalRequests: document.getElementById('totalRequests').textContent,
            successRate: document.getElementById('successRate').textContent,
            avgResponseTime: document.getElementById('avgResponseTime').textContent,
            activeServers: document.getElementById('activeServers').textContent
        },
        history: metricsData,
        exported_at: new Date().toLocaleString()
    };

    const blob = new Blob([JSON.stringify(data, null, 2)], { type: 'application/json' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = `load-balancer-metrics-${Date.now()}.json`;
    document.body.appendChild(a);
    a.click();
    document.body.removeChild(a);
    URL.revokeObjectURL(url);

    showNotification('Metrics exported successfully', 'success');
}

function clearLogs() {
    const logContainer = document.getElementById('requestLog');
    logContainer.innerHTML = '<div class="empty-state"><div class="empty-state-icon">📝</div><p>No requests yet</p></div>';
    showNotification('Request logs cleared', 'info');
}

function togglePauseLogs() {
    logsPaused = !logsPaused;
    const btn = document.getElementById('pauseLogsBtn');
    btn.innerHTML = logsPaused ? '▶️ Resume' : '⏸️ Pause';
    showNotification(logsPaused ? 'Request logging paused' : 'Request logging resumed', 'info');
}

function showNotification(message, type = 'info') {
    const notification = document.createElement('div');
    notification.className = `notification notification-${type}`;
    notification.innerHTML = `
        <span class="notification-icon">${getNotificationIcon(type)}</span>
        <span class="notification-message">${message}</span>
    `;

    document.body.appendChild(notification);

    setTimeout(() => {
        notification.classList.add('show');
    }, 10);

    setTimeout(() => {
        notification.classList.remove('show');
        setTimeout(() => {
            document.body.removeChild(notification);
        }, 300);
    }, 3000);
}

function getNotificationIcon(type) {
    const icons = {
        success: '✓',
        error: '✗',
        warning: '⚠',
        info: 'ℹ'
    };
    return icons[type] || icons.info;
}

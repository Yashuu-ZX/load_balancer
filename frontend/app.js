document.addEventListener('DOMContentLoaded', () => {
    // -----------------------------------------
    // UI ELEMENTS - SIMULATOR
    // -----------------------------------------
    const algoBtns = document.querySelectorAll('.algo-btn');
    const startBtn = document.getElementById('startBtn');
    const resetBtn = document.getElementById('resetBtn');
    const rateSlider = document.getElementById('rateSlider');
    const rateValue = document.getElementById('rateValue');
    const serverToggles = document.querySelectorAll('.server-toggle');
    const connectionsSvg = document.getElementById('connectionsSvg');
    const particlesContainer = document.getElementById('particlesContainer');

    const sourceNode = document.getElementById('node-source');
    const lbNode = document.getElementById('node-lb');
    const serverNodes = [
        document.getElementById('server-1'),
        document.getElementById('server-2'),
        document.getElementById('server-3'),
        document.getElementById('server-4')
    ];

    // -----------------------------------------
    // UI ELEMENTS - OBSERVABILITY
    // -----------------------------------------
    const connStatus = document.getElementById('connectionStatus');
    const valAlgorithm = document.getElementById('valAlgorithm');
    const valTotalReqs = document.getElementById('valTotalReqs');
    const valSuccessRate = document.getElementById('valSuccessRate');
    const valAvgResp = document.getElementById('valAvgResp');
    const serverTableBody = document.querySelector('#serverTable tbody');

    // -----------------------------------------
    // SIMULATOR STATE & LOGIC
    // -----------------------------------------
    let isRunning = false;
    let rate = 2; // Default, will be overridden by WebSocket real RPS
    let currentAlgo = 'round-robin';
    let roundRobinIndex = 0;
    
    // Virtual servers (for the visual sim)
    const servers = [
        { id: 1, on: true, load: 0, reqs: 0, fails: 0, totalRespTime: 0, weight: 4 },
        { id: 2, on: true, load: 0, reqs: 0, fails: 0, totalRespTime: 0, weight: 3 },
        { id: 3, on: true, load: 0, reqs: 0, fails: 0, totalRespTime: 0, weight: 2 },
        { id: 4, on: true, load: 0, reqs: 0, fails: 0, totalRespTime: 0, weight: 1 }
    ];

    let lastSpawnTime = 0;
    const particles = [];
    let animationFrameId = null;

    setTimeout(() => {
        drawConnections();
        window.addEventListener('resize', drawConnections);
    }, 100);

    // LIVE CONTROL PLANE: Sending API requests to C++ Backend
    algoBtns.forEach(btn => {
        btn.addEventListener('click', (e) => {
            algoBtns.forEach(b => b.classList.remove('active'));
            e.target.classList.add('active');
            currentAlgo = e.target.dataset.algo;
            valAlgorithm.textContent = e.target.textContent;
            roundRobinIndex = 0;
            
            let apiAlgo = "ROUND_ROBIN";
            if (currentAlgo === 'least-connections') apiAlgo = "LEAST_CONNECTIONS";
            if (currentAlgo === 'weighted') apiAlgo = "WEIGHTED_ROUND_ROBIN";
            
            fetch('/api/config/algorithm', {
                method: 'POST',
                body: apiAlgo
            }).catch(e => console.error("Control Plane Error:", e));
        });
    });

    rateSlider.addEventListener('input', (e) => {
        rate = parseInt(e.target.value);
        rateValue.textContent = `${rate}/s`;
        // We do not have a backend API to change traffic generation rate yet, 
        // so this just sets the visual simulator rate temporarily.
    });

    serverToggles.forEach(toggle => {
        toggle.addEventListener('click', (e) => {
            const serverId = parseInt(e.target.dataset.server);
            const server = servers.find(s => s.id === serverId);
            server.on = !server.on;
            
            if (server.on) {
                e.target.classList.add('on');
                e.target.textContent = `S${serverId}: ON`;
                e.target.style.color = 'var(--green)';
                e.target.style.borderColor = 'rgba(34, 197, 94, 0.3)';
                document.getElementById(`server-${serverId}`).classList.remove('offline');
            } else {
                e.target.classList.remove('on');
                e.target.textContent = `S${serverId}: OFF`;
                e.target.style.color = 'var(--red)';
                e.target.style.borderColor = 'rgba(239, 68, 68, 0.3)';
                const serverCard = document.getElementById(`server-${serverId}`);
                serverCard.classList.add('offline');
                server.load = 0; 
                updateServerSimUI(serverId);
            }
            
            fetch('/api/config/server', {
                method: 'POST',
                body: JSON.stringify({id: serverId.toString(), healthy: server.on})
            }).catch(e => console.error("Control Plane Error:", e));
        });
    });

    startBtn.addEventListener('click', () => {
        isRunning = !isRunning;
        if (isRunning) {
            startBtn.innerHTML = '<span class="icon">⏸</span> <span class="text">Pause Sim</span>';
            startBtn.style.backgroundColor = '#f59e0b';
            startBtn.style.borderColor = '#f59e0b';
            lastSpawnTime = performance.now();
            animate();
        } else {
            startBtn.innerHTML = '<span class="icon">▶</span> <span class="text">Start Sim</span>';
            startBtn.style.backgroundColor = 'var(--accent)';
            startBtn.style.borderColor = 'var(--accent)';
            cancelAnimationFrame(animationFrameId);
        }
    });

    resetBtn.addEventListener('click', () => {
        servers.forEach(s => {
            s.load = 0; s.reqs = 0; s.fails = 0; s.totalRespTime = 0;
            updateServerSimUI(s.id);
        });
        particles.forEach(p => p.element.remove());
        particles.length = 0;
        roundRobinIndex = 0;
        throughputChart.update();
    });

    function getCenterCoords(element) {
        const canvasRect = document.querySelector('.simulator-canvas').getBoundingClientRect();
        const rect = element.getBoundingClientRect();
        return {
            x: rect.left - canvasRect.left + rect.width / 2,
            y: rect.top - canvasRect.top + rect.height / 2
        };
    }

    function drawConnections() {
        connectionsSvg.innerHTML = ''; 
        const sourcePos = getCenterCoords(sourceNode);
        const lbPos = getCenterCoords(lbNode);
        drawLine(sourcePos, lbPos);
        serverNodes.forEach(node => {
            const serverPos = getCenterCoords(node);
            drawLine(lbPos, serverPos);
        });
    }

    function drawLine(p1, p2) {
        const line = document.createElementNS('http://www.w3.org/2000/svg', 'line');
        line.setAttribute('x1', p1.x); line.setAttribute('y1', p1.y);
        line.setAttribute('x2', p2.x); line.setAttribute('y2', p2.y);
        connectionsSvg.appendChild(line);
    }

    function selectServer() {
        const onlineServers = servers.filter(s => s.on);
        if (onlineServers.length === 0) return null;
        switch(currentAlgo) {
            case 'round-robin':
                const selectedRR = onlineServers[roundRobinIndex % onlineServers.length];
                roundRobinIndex++;
                return selectedRR;
            case 'least-connections':
                return onlineServers.reduce((prev, curr) => prev.load < curr.load ? prev : curr);
            case 'random':
                return onlineServers[Math.floor(Math.random() * onlineServers.length)];
            case 'weighted':
                let totalWeight = onlineServers.reduce((sum, s) => sum + s.weight, 0);
                let random = Math.random() * totalWeight;
                for (let s of onlineServers) {
                    random -= s.weight;
                    if (random <= 0) return s;
                }
                return onlineServers[0];
        }
        return null;
    }

    function spawnParticle() {
        const sourcePos = getCenterCoords(sourceNode);
        const lbPos = getCenterCoords(lbNode);
        const el = document.createElement('div');
        el.className = 'particle';
        particlesContainer.appendChild(el);
        const targetServer = selectServer();

        particles.push({
            element: el,
            stage: 'to_lb',
            progress: 0,
            targetServer: targetServer,
            sourcePos: sourcePos,
            lbPos: lbPos,
            destPos: targetServer ? getCenterCoords(document.getElementById(`server-${targetServer.id}`)) : null,
            speed: 1.5 
        });
    }

    function updateServerSimUI(id) {
        const server = servers.find(s => s.id === id);
        const card = document.getElementById(`server-${id}`);
        if (!card) return;
        
        card.querySelector('.reqs').textContent = server.reqs;
        card.querySelector('.load-val').textContent = server.load;
        let loadPercent = Math.min(100, (server.load / 10) * 100);
        card.querySelector('.load-bar-fill').style.width = `${loadPercent}%`;
        
        if (loadPercent > 80) {
            card.querySelector('.load-bar-fill').style.backgroundColor = 'var(--red)';
            card.style.borderColor = 'var(--red)';
        } else if (loadPercent > 50) {
            card.querySelector('.load-bar-fill').style.backgroundColor = '#f59e0b';
            card.style.borderColor = '#f59e0b';
        } else {
            card.querySelector('.load-bar-fill').style.backgroundColor = 'var(--green)';
            card.style.borderColor = server.on ? 'var(--green)' : '#374151';
        }
    }

    function animate(currentTime) {
        if (!isRunning) return;
        const msPerSpawn = rate > 0 ? 1000 / rate : 100000;
        if (currentTime - lastSpawnTime > msPerSpawn && rate > 0) {
            spawnParticle();
            lastSpawnTime = currentTime;
        }

        for (let i = particles.length - 1; i >= 0; i--) {
            const p = particles[i];
            
            if (p.stage === 'to_lb') {
                p.progress += p.speed * 0.01;
                if (p.progress >= 1) {
                    if (!p.targetServer) {
                        p.element.remove();
                        particles.splice(i, 1);
                        continue;
                    }
                    p.stage = 'to_server';
                    p.progress = 0;
                } else {
                    const x = p.sourcePos.x + (p.lbPos.x - p.sourcePos.x) * p.progress;
                    const y = p.sourcePos.y + (p.lbPos.y - p.sourcePos.y) * p.progress;
                    p.element.style.left = `${x}px`; p.element.style.top = `${y}px`;
                }
            } 
            else if (p.stage === 'to_server') {
                p.progress += p.speed * 0.01;
                if (p.progress >= 1) {
                    p.stage = 'processing';
                    p.element.style.display = 'none';
                    
                    if (p.targetServer.on) {
                        p.targetServer.reqs++;
                        p.targetServer.load++;
                        updateServerSimUI(p.targetServer.id);
                        
                        const processingTime = 50 + Math.random() * 150; 
                        setTimeout(() => {
                            if (p.targetServer.load > 0) {
                                p.targetServer.load--;
                                updateServerSimUI(p.targetServer.id);
                            }
                            const idx = particles.indexOf(p);
                            if (idx > -1) {
                                p.element.remove();
                                particles.splice(idx, 1);
                            }
                        }, processingTime);
                    } else {
                        p.element.remove();
                        particles.splice(i, 1);
                    }
                } else {
                    const x = p.lbPos.x + (p.destPos.x - p.lbPos.x) * p.progress;
                    const y = p.lbPos.y + (p.destPos.y - p.lbPos.y) * p.progress;
                    p.element.style.left = `${x}px`; p.element.style.top = `${y}px`;
                }
            }
        }
        animationFrameId = requestAnimationFrame(animate);
    }

    // -----------------------------------------
    // OBSERVABILITY CHART & ENGINE (WebSockets)
    // -----------------------------------------
    Chart.defaults.color = '#9ca3af';
    Chart.defaults.borderColor = 'rgba(255,255,255,0.1)';
    
    const ctxThroughput = document.getElementById('throughputChart').getContext('2d');
    const throughputChart = new Chart(ctxThroughput, {
        type: 'line',
        data: {
            labels: Array(60).fill(''),
            datasets: [{
                label: 'Requests per Second',
                data: Array(60).fill(0),
                borderColor: '#00d0b4',
                backgroundColor: 'rgba(0, 208, 180, 0.1)',
                borderWidth: 2,
                fill: true,
                tension: 0.4,
                pointRadius: 0
            }]
        },
        options: {
            responsive: true,
            maintainAspectRatio: false,
            scales: {
                y: { beginAtZero: true, suggestedMax: 10 },
                x: { display: false }
            },
            animation: { duration: 0 }
        }
    });

    // WebSocket Connection
    let ws;
    function connect() {
        connStatus.textContent = '● Connecting...';
        connStatus.className = 'disconnected';
        
        ws = new WebSocket(`ws://${window.location.hostname}:8081`);
        
        ws.onopen = () => {
            connStatus.textContent = '● Live Metrics Active';
            connStatus.className = 'connected';
            connStatus.title = 'Connected to C++ Backend via WebSockets';
        };
        
        ws.onclose = () => {
            connStatus.textContent = '● Disconnected';
            connStatus.className = 'disconnected';
            setTimeout(connect, 2000);
        };
        
        ws.onmessage = (event) => {
            const data = JSON.parse(event.data);
            
            // Update Summary Stats from Real Backend Data
            valTotalReqs.textContent = data.total_requests;
            
            const successRate = data.total_requests > 0 
                ? ((data.successful_requests / data.total_requests) * 100).toFixed(1)
                : 0;
            valSuccessRate.textContent = `${successRate}%`;
            valAvgResp.textContent = `${data.avg_response_time.toFixed(2)}ms`;

            // Update Chart
            if (data.request_rate_history && data.request_rate_history.length > 0) {
                let history = data.request_rate_history;
                // Pad with zeros at the start so the graph anchors to the right (present time)
                if (history.length < 60) {
                    history = Array(60 - history.length).fill(0).concat(history);
                }
                throughputChart.data.datasets[0].data = history;
                throughputChart.update();
            }

            // Sync Servers Table
            if (data.servers && data.servers.length > 0) {
                serverTableBody.innerHTML = '';
                data.servers.forEach(server => {
                    // Extract numeric ID from backend string (e.g. "server1" -> 1)
                    const numId = parseInt(server.id.replace(/\D/g, ''));
                    
                    // Update visual sim state to match backend
                    const simServer = servers.find(s => s.id === numId);
                    if (simServer) {
                        if (simServer.on !== server.healthy) {
                            simServer.on = server.healthy;
                            updateServerSimUI(numId);
                        }
                    }
                    
                    const tr = document.createElement('tr');
                    tr.innerHTML = `
                        <td>Server ${server.id}</td>
                        <td><span class="status-badge ${server.healthy ? 'status-up' : 'status-down'}">${server.healthy ? 'HEALTHY' : 'DOWN'}</span></td>
                        <td>${simServer ? simServer.reqs : 0}</td>
                        <td>${server.active_connections} connections</td>
                        <td>-</td>
                    `;
                    serverTableBody.appendChild(tr);
                });
            }

            // In a full implementation, we'd also receive server-specific stats from the WS.
            // For now, the visual simulator tracks the UI state.
        };
    }

    connect();

});

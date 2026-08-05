document.addEventListener('DOMContentLoaded', () => {
    // UI Elements
    const algoBtns = document.querySelectorAll('.algo-btn');
    const startBtn = document.getElementById('startBtn');
    const resetBtn = document.getElementById('resetBtn');
    const rateSlider = document.getElementById('rateSlider');
    const rateValue = document.getElementById('rateValue');
    const serverToggles = document.querySelectorAll('.server-toggle');
    const connectionsSvg = document.getElementById('connectionsSvg');
    const particlesContainer = document.getElementById('particlesContainer');

    // DOM Nodes for coordinates
    const sourceNode = document.getElementById('node-source');
    const lbNode = document.getElementById('node-lb');
    const serverNodes = [
        document.getElementById('server-1'),
        document.getElementById('server-2'),
        document.getElementById('server-3'),
        document.getElementById('server-4')
    ];

    // State
    let isRunning = false;
    let rate = 2; // Requests per second
    let currentAlgo = 'round-robin';
    let roundRobinIndex = 0;
    
    // Server state
    const servers = [
        { id: 1, on: true, load: 0, reqs: 0, weight: 4 },
        { id: 2, on: true, load: 0, reqs: 0, weight: 3 },
        { id: 3, on: true, load: 0, reqs: 0, weight: 2 },
        { id: 4, on: true, load: 0, reqs: 0, weight: 1 }
    ];

    let lastSpawnTime = 0;
    const particles = [];
    let animationFrameId = null;

    // Wait a brief moment to ensure layout is complete before drawing lines
    setTimeout(() => {
        drawConnections();
        window.addEventListener('resize', drawConnections);
    }, 100);

    // Event Listeners
    algoBtns.forEach(btn => {
        btn.addEventListener('click', (e) => {
            algoBtns.forEach(b => b.classList.remove('active'));
            e.target.classList.add('active');
            currentAlgo = e.target.dataset.algo;
            // Reset round robin index when switching algorithms to be safe
            roundRobinIndex = 0;
        });
    });

    rateSlider.addEventListener('input', (e) => {
        rate = parseInt(e.target.value);
        rateValue.textContent = `${rate}/s`;
    });

    startBtn.addEventListener('click', () => {
        isRunning = !isRunning;
        if (isRunning) {
            startBtn.innerHTML = '<span class="icon">⏸</span> <span class="text">Pause</span>';
            startBtn.style.backgroundColor = '#f59e0b'; // Amber color for pause
            startBtn.style.borderColor = '#f59e0b';
            lastSpawnTime = performance.now();
            animate();
        } else {
            startBtn.innerHTML = '<span class="icon">▶</span> <span class="text">Start</span>';
            startBtn.style.backgroundColor = 'var(--accent)';
            startBtn.style.borderColor = 'var(--accent)';
            cancelAnimationFrame(animationFrameId);
        }
    });

    resetBtn.addEventListener('click', () => {
        servers.forEach(s => {
            s.load = 0;
            s.reqs = 0;
            updateServerUI(s.id);
        });
        particles.forEach(p => p.element.remove());
        particles.length = 0;
        roundRobinIndex = 0;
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
                server.load = 0; // Drop active load
                updateServerUI(serverId);
            }
        });
    });

    // Helper: Get center coordinates of an element relative to the canvas
    function getCenterCoords(element) {
        const canvasRect = document.querySelector('.simulator-canvas').getBoundingClientRect();
        const rect = element.getBoundingClientRect();
        
        return {
            x: rect.left - canvasRect.left + rect.width / 2,
            y: rect.top - canvasRect.top + rect.height / 2
        };
    }

    // Draw lines connecting nodes
    function drawConnections() {
        connectionsSvg.innerHTML = ''; // Clear existing
        
        const sourcePos = getCenterCoords(sourceNode);
        const lbPos = getCenterCoords(lbNode);

        // Draw line from source to LB
        drawLine(sourcePos, lbPos);

        // Draw lines from LB to servers
        serverNodes.forEach(node => {
            const serverPos = getCenterCoords(node);
            drawLine(lbPos, serverPos);
        });
    }

    function drawLine(p1, p2) {
        const line = document.createElementNS('http://www.w3.org/2000/svg', 'line');
        line.setAttribute('x1', p1.x);
        line.setAttribute('y1', p1.y);
        line.setAttribute('x2', p2.x);
        line.setAttribute('y2', p2.y);
        connectionsSvg.appendChild(line);
    }

    // Load Balancing Algorithms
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
                // Simple weighted selection
                let totalWeight = onlineServers.reduce((sum, s) => sum + s.weight, 0);
                let random = Math.random() * totalWeight;
                for (let s of onlineServers) {
                    random -= s.weight;
                    if (random <= 0) return s;
                }
                return onlineServers[0]; // Fallback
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
            stage: 'to_lb', // 'to_lb' -> 'to_server' -> 'processing' -> 'done'
            progress: 0,
            targetServer: targetServer,
            sourcePos: sourcePos,
            lbPos: lbPos,
            // If server offline, particle just goes to LB and disappears
            destPos: targetServer ? getCenterCoords(document.getElementById(`server-${targetServer.id}`)) : null,
            speed: 1.5 // units per frame roughly
        });
    }

    function updateServerUI(id) {
        const server = servers.find(s => s.id === id);
        const card = document.getElementById(`server-${id}`);
        if (!card) return;
        
        card.querySelector('.reqs').textContent = server.reqs;
        card.querySelector('.load-val').textContent = server.load;
        
        // Update load bar (max visual load say 10)
        let loadPercent = Math.min(100, (server.load / 10) * 100);
        card.querySelector('.load-bar-fill').style.width = `${loadPercent}%`;
        
        // Color based on load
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
        
        // Spawn logic
        const msPerSpawn = 1000 / rate;
        if (currentTime - lastSpawnTime > msPerSpawn) {
            spawnParticle();
            lastSpawnTime = currentTime;
        }

        // Particle update logic
        for (let i = particles.length - 1; i >= 0; i--) {
            const p = particles[i];
            
            if (p.stage === 'to_lb') {
                p.progress += p.speed * 0.01;
                if (p.progress >= 1) {
                    if (!p.targetServer) {
                        // Drop request (all servers offline)
                        p.element.remove();
                        particles.splice(i, 1);
                        continue;
                    }
                    p.stage = 'to_server';
                    p.progress = 0;
                } else {
                    const x = p.sourcePos.x + (p.lbPos.x - p.sourcePos.x) * p.progress;
                    const y = p.sourcePos.y + (p.lbPos.y - p.sourcePos.y) * p.progress;
                    p.element.style.left = `${x}px`;
                    p.element.style.top = `${y}px`;
                }
            } 
            else if (p.stage === 'to_server') {
                p.progress += p.speed * 0.01;
                if (p.progress >= 1) {
                    p.stage = 'processing';
                    p.element.style.display = 'none'; // hide in server
                    
                    if (p.targetServer.on) {
                        p.targetServer.reqs++;
                        p.targetServer.load++;
                        updateServerUI(p.targetServer.id);
                        
                        // Simulate processing time (0.5s to 2s)
                        const processingTime = 500 + Math.random() * 1500;
                        setTimeout(() => {
                            if (p.targetServer.load > 0) {
                                p.targetServer.load--;
                                updateServerUI(p.targetServer.id);
                            }
                            // Clean up particle object
                            const idx = particles.indexOf(p);
                            if (idx > -1) {
                                p.element.remove();
                                particles.splice(idx, 1);
                            }
                        }, processingTime);
                    } else {
                        // Server turned off while request in flight
                        p.element.remove();
                        particles.splice(i, 1);
                    }
                } else {
                    const x = p.lbPos.x + (p.destPos.x - p.lbPos.x) * p.progress;
                    const y = p.lbPos.y + (p.destPos.y - p.lbPos.y) * p.progress;
                    p.element.style.left = `${x}px`;
                    p.element.style.top = `${y}px`;
                }
            }
        }

        animationFrameId = requestAnimationFrame(animate);
    }
});

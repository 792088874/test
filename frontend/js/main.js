(function () {
    'use strict';

    // Auto-detect host from page URL (avoids localhost IPv6 issues)
    const wsHost = window.location.hostname || '127.0.0.1';

    // ── Init Managers ──
    const ws = new WsClient(`ws://${wsHost}:9000`);
    const mapManager = new MapManager();
    const ui = new UIManager();

    window.mapManager = mapManager;

    // ── WebSocket Events ──
    ws.on('connected', () => {
        ui.updateConnectionStatus(true);
        ui.addPacket({
            data_type: 'heartbeat',
            source: 'system',
            sequence: 0,
            timestamp: Math.floor(Date.now() / 1000)
        });
    });

    ws.on('disconnected', () => {
        ui.updateConnectionStatus(false);
    });

    ws.on('reconnecting', () => {
        const dot = document.getElementById('conn-status');
        dot.className = 'status-dot connecting';
        document.getElementById('conn-text').textContent = '重连中...';
    });

    ws.on('data', (data) => {
        if (data.data_type === 'peer_list') {
            ui.updatePeerList(data.peers || []);
            if (data.client_count !== undefined) {
                ui.updateClientCount(data.client_count);
            }
            return;
        }

        ui.addPacket(data);

        if (data.data_type === 'position') {
            mapManager.updatePosition(data);
        }

        if (data.client_count !== undefined) {
            ui.updateClientCount(data.client_count);
        }
    });

    ws.on('error', (msg) => {
        console.error('WS error:', msg);
    });

    // ── Connect WebSocket first (before map, in case Leaflet CDN is slow) ──
    function connectWs(port) {
        ws.url = `ws://${wsHost}:${port}`;
        ws.connect();
    }
    connectWs(9000);

    // ── Init UI & Map ──
    ui.init();
    mapManager.initLeaflet();

    // ── Keyboard shortcuts ──
    document.addEventListener('keydown', (e) => {
        if (e.key === 'c' && e.ctrlKey) {
            e.preventDefault();
            document.getElementById('btn-clear').click();
        }
    });

    console.log('CTSimulation frontend loaded, connecting to ws://' + wsHost + ':9000');
})();

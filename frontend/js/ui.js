class UIManager {
    constructor() {
        this.packetCount = 0;
        this.pktRate = 0;
        this.rateInterval = null;
        this.rateCounter = 0;
    }

    init() {
        // Tab switching
        document.querySelectorAll('.tab').forEach(tab => {
            tab.addEventListener('click', () => {
                document.querySelectorAll('.tab').forEach(t => t.classList.remove('active'));
                document.querySelectorAll('.tab-content').forEach(tc => tc.classList.remove('active'));
                tab.classList.add('active');
                document.getElementById('tab-' + tab.dataset.tab).classList.add('active');
            });
        });

        // Map select
        document.getElementById('map-select').addEventListener('change', (e) => {
            document.querySelectorAll('.map-container').forEach(m => m.classList.remove('active'));
            document.getElementById('map-' + e.target.value).classList.add('active');
            if (e.target.value === 'iframe') {
                this._initIframe();
            }
        });

        // Clear button
        document.getElementById('btn-clear').addEventListener('click', () => {
            document.getElementById('packet-list').innerHTML = '';
            this.packetCount = 0;
            if (window.mapManager) window.mapManager.clearAll();
        });

        // Rate counter
        this.rateInterval = setInterval(() => {
            this.pktRate = this.rateCounter;
            this.rateCounter = 0;
            document.getElementById('pkt-rate').textContent = this.pktRate;
        }, 1000);

        // Clock
        setInterval(() => {
            document.getElementById('footer-time').textContent = new Date().toLocaleTimeString();
        }, 1000);

        // Apply config
        document.getElementById('btn-apply-config').addEventListener('click', () => {
            const center = document.getElementById('cfg-map-center').value.split(',');
            if (center.length === 2 && window.mapManager) {
                window.mapManager.setCenter(parseFloat(center[0]), parseFloat(center[1]));
            }
        });
    }

    updateConnectionStatus(connected) {
        const dot = document.getElementById('conn-status');
        const text = document.getElementById('conn-text');
        dot.className = 'status-dot ' + (connected ? 'connected' : 'disconnected');
        text.textContent = connected ? '已连接' : '未连接';

        const panelDot = document.getElementById('panel-conn-status');
        const panelText = document.getElementById('panel-conn-text');
        if (panelDot) panelDot.className = 'status-dot ' + (connected ? 'connected' : 'disconnected');
        if (panelText) panelText.textContent = connected ? '已连接' : '未连接';
    }

    addPacket(data) {
        this.packetCount++;
        this.rateCounter++;

        const list = document.getElementById('packet-list');
        const item = document.createElement('div');
        item.className = 'packet-item';

        const typeNames = {
            'position': '位置',
            'status': '状态',
            'heartbeat': '心跳'
        };
        const typeClass = 'type-' + (data.data_type || 'raw');
        const typeName = typeNames[data.data_type] || data.data_type;

        const time = data.timestamp
            ? new Date(data.timestamp * 1000).toLocaleTimeString()
            : new Date().toLocaleTimeString();

        item.innerHTML = `
            <span>${this.packetCount}</span>
            <span class="${typeClass}">${typeName}</span>
            <span>${data.source || '-'}</span>
            <span>${time}</span>
        `;

        item.addEventListener('click', () => {
            document.querySelectorAll('.packet-item').forEach(pi => pi.classList.remove('selected'));
            item.classList.add('selected');
            this.showDetail(data);
            document.querySelector('.tab[data-tab="detail"]').click();
        });

        list.insertBefore(item, list.firstChild);

        // Limit
        while (list.children.length > 500) {
            list.removeChild(list.lastChild);
        }

        // Queue indicator
        if (data.queue_size !== undefined) {
            document.getElementById('queue-size').textContent = data.queue_size;
        }
    }

    showDetail(data) {
        const el = document.getElementById('detail-content');
        if (!data) {
            el.innerHTML = '<p class="hint">选择一个数据包查看详情</p>';
            return;
        }

        const rows = [
            { label: '数据包类型', value: data.data_type || '-' },
            { label: '序列号', value: data.sequence || '-' },
            { label: '来源地址', value: data.source || '-' },
            { label: '时间戳', value: data.timestamp ? new Date(data.timestamp * 1000).toLocaleString() : '-' },
        ];

        if (data.data_type === 'position') {
            rows.push({ label: '纬度', value: data.latitude?.toFixed(6) });
            rows.push({ label: '经度', value: data.longitude?.toFixed(6) });
            rows.push({ label: '海拔 (m)', value: data.altitude?.toFixed(1) });
            rows.push({ label: '速度 (m/s)', value: data.speed?.toFixed(1) });
            rows.push({ label: '航向 (°)', value: data.heading?.toFixed(1) });
            rows.push({ label: '定位质量', value: data.fix_quality });
        } else if (data.data_type === 'status') {
            rows.push({ label: '设备ID', value: '0x' + (data.device_id || 0).toString(16) });
            rows.push({ label: '工作模式', value: data.mode });
            rows.push({ label: '温度 (°C)', value: data.temperature?.toFixed(1) });
            rows.push({ label: '电压 (V)', value: data.voltage?.toFixed(2) });
            rows.push({ label: '错误码', value: '0x' + (data.errors || 0).toString(16) });
            if (data.metrics) {
                for (const [k, v] of Object.entries(data.metrics)) {
                    rows.push({ label: k, value: v });
                }
            }
        }

        el.innerHTML = rows.map(r => `
            <div class="detail-row">
                <span class="label">${r.label}</span>
                <span class="value">${r.value ?? '-'}</span>
            </div>
        `).join('');
    }

    updatePeerList(peers) {
        const list = document.getElementById('peer-list');
        if (!list) return;

        // Update panel client count (include all online + offline)
        const panelClients = document.getElementById('panel-clients');
        if (panelClients) panelClients.textContent = peers.length;

        if (peers.length === 0) {
            list.innerHTML = '<div class="packet-item" style="justify-content:center;color:var(--text-dim);padding:20px;">暂无其他在线成员</div>';
            return;
        }

        list.innerHTML = '';
        for (const p of peers) {
            const item = document.createElement('div');
            item.className = 'packet-item';
            item.style.gridTemplateColumns = '120px 100px 60px 1fr';

            const online = p.online !== false;
            const statusClass = online ? 'type-heartbeat' : '';
            const statusText = online ? '在线' : '离线';

            const timeSince = p.last_seen
                ? Math.floor((Date.now() - new Date(p.last_seen).getTime()) / 1000) + 's前'
                : '-';

            item.innerHTML = `
                <span style="font-size:11px;font-family:Consolas,monospace;color:var(--accent)">${p.system_id || '-'}</span>
                <span style="font-size:11px;font-family:Consolas,monospace">${p.ip || '-'}:${p.ws_port || '-'}</span>
                <span style="font-size:11px;color:var(--warning)">${p.group_id || '-'}</span>
                <span class="${statusClass}" style="font-size:11px">${statusText}</span>
            `;

            // Click to show detail
            item.addEventListener('click', () => {
                document.querySelectorAll('.packet-item').forEach(pi => pi.classList.remove('selected'));
                item.classList.add('selected');
                const detail = document.getElementById('detail-content');
                detail.innerHTML = `
                    <div class="detail-row"><span class="label">系统ID</span><span class="value">${p.system_id || '-'}</span></div>
                    <div class="detail-row"><span class="label">名称</span><span class="value">${p.system_name || '-'}</span></div>
                    <div class="detail-row"><span class="label">IP地址</span><span class="value">${p.ip || '-'}</span></div>
                    <div class="detail-row"><span class="label">所属组</span><span class="value">${p.group_id || '-'}</span></div>
                    <div class="detail-row"><span class="label">WS端口</span><span class="value">${p.ws_port || '-'}</span></div>
                    <div class="detail-row"><span class="label">HTTP端口</span><span class="value">${p.http_port || '-'}</span></div>
                    <div class="detail-row"><span class="label">状态</span><span class="value">${statusText}</span></div>
                `;
                document.querySelector('.tab[data-tab="detail"]').click();
            });

            list.appendChild(item);
        }
    }

    updateClientCount(n) {
        document.getElementById('client-count').textContent = n;
        const panelClients = document.getElementById('panel-clients');
        if (panelClients) panelClients.textContent = n;
    }

    _initIframe() {
        const container = document.getElementById('map-iframe');
        if (container.querySelector('iframe')) return;

        // User-configurable local GIS URL
        const gisUrl = 'http://localhost:8080/gis';  // ← change this

        const iframe = document.createElement('iframe');
        iframe.src = gisUrl;
        iframe.style.width = '100%';
        iframe.style.height = '100%';
        iframe.style.border = 'none';
        container.innerHTML = '';
        container.appendChild(iframe);
    }
}

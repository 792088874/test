class WsClient {
    constructor(url) {
        this.url = url;
        this.ws = null;
        this.reconnectTimer = null;
        this.autoReconnect = true;
        this.reconnectDelay = 3000;
        this.listeners = {};
        this.connected = false;
    }

    connect() {
        if (this.ws && this.ws.readyState === WebSocket.OPEN) return;

        try {
            this.ws = new WebSocket(this.url);
        } catch (e) {
            this._emit('error', e.message);
            this._scheduleReconnect();
            return;
        }

        this.ws.onopen = () => {
            this.connected = true;
            this._emit('connected');
        };

        this.ws.onmessage = (event) => {
            try {
                const data = JSON.parse(event.data);
                this._emit('data', data);
                this._emit(`data:${data.data_type}`, data);
            } catch (e) {
                this._emit('raw', event.data);
            }
        };

        this.ws.onclose = () => {
            this.connected = false;
            this._emit('disconnected');
            this._scheduleReconnect();
        };

        this.ws.onerror = () => {
            this._emit('error', 'WebSocket error');
        };
    }

    disconnect() {
        this.autoReconnect = false;
        if (this.reconnectTimer) {
            clearTimeout(this.reconnectTimer);
            this.reconnectTimer = null;
        }
        if (this.ws) {
            this.ws.close();
            this.ws = null;
        }
        this.connected = false;
    }

    send(data) {
        if (this.ws && this.ws.readyState === WebSocket.OPEN) {
            this.ws.send(typeof data === 'string' ? data : JSON.stringify(data));
        }
    }

    on(event, callback) {
        if (!this.listeners[event]) this.listeners[event] = [];
        this.listeners[event].push(callback);
        return () => {
            this.listeners[event] = this.listeners[event].filter(cb => cb !== callback);
        };
    }

    off(event, callback) {
        if (!this.listeners[event]) return;
        this.listeners[event] = this.listeners[event].filter(cb => cb !== callback);
    }

    _emit(event, data) {
        const cbs = this.listeners[event] || [];
        cbs.forEach(cb => {
            try { cb(data); } catch (e) { console.error('WsClient listener error:', e); }
        });
    }

    _scheduleReconnect() {
        if (!this.autoReconnect) return;
        if (this.reconnectTimer) clearTimeout(this.reconnectTimer);
        this.reconnectTimer = setTimeout(() => {
            this._emit('reconnecting');
            this.connect();
        }, this.reconnectDelay);
    }
}

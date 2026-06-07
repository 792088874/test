class MapManager {
    constructor() {
        this.map = null;
        this.markers = {};
        this.trails = {};
        this.maxMarkers = 100;
        this.defaultCenter = [39.9042, 116.4074];
        this.defaultZoom = 12;
        this.layers = {};
        this.activeLayer = null;
        this.loadedTiles = 0;
        this.totalTiles = 0;
    }

    initLeaflet() {
        if (this.map) {
            this.map.invalidateSize();
            return;
        }

        // ── Tile Layer Definitions ──
        // 高德地图（国内访问最快，无需 API Key）
        const tileLayers = {
            light: {
                name: '标准',
                url: 'https://webrd0{s}.is.autonavi.com/appmaptile?lang=zh_cn&size=1&scale=1&style=8&x={x}&y={y}&z={z}',
                subdomains: ['1', '2', '3', '4'],
                attr: '&copy; 高德地图'
            },
            satellite: {
                name: '卫星',
                url: 'https://webst0{s}.is.autonavi.com/appmaptile?style=6&x={x}&y={y}&z={z}',
                subdomains: ['1', '2', '3', '4'],
                attr: '&copy; 高德地图'
            },
            dark: {
                name: '暗色（国外源，可能较慢）',
                url: 'https://{s}.basemaps.cartocdn.com/dark_all/{z}/{x}/{y}{r}.png',
                subdomains: 'abc',
                attr: '&copy; <a href="https://www.openstreetmap.org/copyright">OSM</a> &copy; CARTO'
            }
        };

        this.map = L.map('map-leaflet', {
            center: this.defaultCenter,
            zoom: this.defaultZoom,
            zoomControl: true,
            attributionControl: true,
            fadeAnimation: false
        });

        // Create tile layers
        for (const [id, cfg] of Object.entries(tileLayers)) {
            this.layers[id] = L.tileLayer(cfg.url, {
                maxZoom: 19,
                subdomains: cfg.subdomains,
                attribution: cfg.attr,
                errorTileUrl: ''
            });
        }

        // ── Default: 高德标准地图 ──
        this.activeLayer = 'light';
        this.layers.light.addTo(this.map);

        // ── Tile loading indicator ──
        this._addLoadingIndicator();

        // ── Layer Switcher ──
        L.control.layers(
            Object.fromEntries(
                Object.entries(tileLayers).map(([id, cfg]) => [cfg.name, this.layers[id]])
            ),
            {},
            { position: 'bottomright' }
        ).addTo(this.map);

        // ── Scale ──
        L.control.scale({
            position: 'bottomleft',
            metric: true,
            imperial: false
        }).addTo(this.map);

        // ── GPS Coordinate Display ──
        this._addCoordDisplay();

        // ── Legend ──
        this._addLegend();

        setTimeout(() => this.map.invalidateSize(), 200);
    }

    // ── Tile Loading Indicator ──
    _addLoadingIndicator() {
        const el = document.createElement('div');
        el.id = 'map-loading';
        el.className = 'map-loading';
        el.textContent = '加载地图...';
        this.map.addControl({ onAdd: () => el, position: 'topleft' });

        let timer = null;
        this.map.on('tileloadstart', () => {
            el.style.display = 'block';
            if (timer) clearTimeout(timer);
        });
        this.map.on('tileload', () => {
            if (timer) clearTimeout(timer);
            timer = setTimeout(() => { el.style.display = 'none'; }, 500);
        });
        this.map.on('tileerror', (e) => {
            if (timer) clearTimeout(timer);
            el.textContent = '部分瓦片加载失败，切换底图试试';
            el.style.display = 'block';
            el.style.background = 'rgba(233,69,96,0.9)';
            timer = setTimeout(() => { el.style.display = 'none'; }, 4000);
        });
    }

    // ── GPS Coordinates on Mouse Move ──
    _addCoordDisplay() {
        const el = document.createElement('div');
        el.id = 'map-coords';
        el.className = 'leaflet-control map-coords';
        el.innerHTML = '纬度: -- | 经度: --';
        this.map.addControl({ onAdd: () => el, position: 'bottomleft' });

        this.map.on('mousemove', (e) => {
            el.innerHTML = `纬度: ${e.latlng.lat.toFixed(6)} | 经度: ${e.latlng.lng.toFixed(6)}`;
        });
    }

    // ── Legend ──
    _addLegend() {
        const el = document.createElement('div');
        el.id = 'map-legend';
        el.className = 'leaflet-control map-legend';
        el.innerHTML = `
            <div class="legend-title">图例</div>
            <div class="legend-item"><span class="legend-dot pos"></span> 位置数据</div>
            <div class="legend-item"><span class="legend-dot trail"></span> 移动轨迹</div>
        `;
        this.map.addControl({ onAdd: () => el, position: 'bottomright' });
    }

    // ── Pulsing Marker DivIcon ──
    _createMarkerIcon(color = '#00d4ff') {
        return L.divIcon({
            className: 'custom-marker-wrapper',
            html: `<div class="custom-marker-pulse" style="--marker-color: ${color}">
                       <div class="custom-marker-dot" style="background: ${color};"></div>
                   </div>`,
            iconSize: [24, 24],
            iconAnchor: [12, 12]
        });
    }

    updatePosition(data) {
        if (!this.map) return;

        const latlng = [data.latitude, data.longitude];
        const src = data.source || 'default';
        const color = this._hashColor(src);

        // Update or create marker
        if (this.markers[src]) {
            this.markers[src].setLatLng(latlng);
            const el = this.markers[src].getElement();
            if (el) {
                el.classList.remove('marker-bounce');
                void el.offsetWidth;
                el.classList.add('marker-bounce');
            }
        } else {
            if (Object.keys(this.markers).length >= this.maxMarkers) {
                const oldest = Object.keys(this.markers)[0];
                this.removeMarker(oldest);
            }

            const icon = this._createMarkerIcon(color);
            const marker = L.marker(latlng, { icon }).addTo(this.map);

            marker.bindPopup(`
                <div class="popup-content">
                    <div style="font-weight:bold;margin-bottom:4px;">来源: ${src}</div>
                    <div>纬度: ${data.latitude?.toFixed(6)}</div>
                    <div>经度: ${data.longitude?.toFixed(6)}</div>
                    <div>海拔: ${data.altitude?.toFixed(1) ?? '-'} m</div>
                    <div>速度: ${data.speed?.toFixed(1) ?? '-'} m/s</div>
                    <div>航向: ${data.heading?.toFixed(1) ?? '-'}°</div>
                    <div style="margin-top:4px;font-size:11px;color:#888;">
                        ${new Date().toLocaleString()}
                    </div>
                </div>
            `);

            this.markers[src] = marker;
        }

        // ── Trail ──
        if (!this.trails[src]) {
            this.trails[src] = L.polyline([], {
                color: color,
                weight: 2,
                opacity: 0.5,
                smoothFactor: 1
            }).addTo(this.map);

            this.trails[src + '_glow'] = L.polyline([], {
                color: color,
                weight: 6,
                opacity: 0.15,
                smoothFactor: 1
            }).addTo(this.map);
        }

        const trail = this.trails[src];
        const glow = this.trails[src + '_glow'];
        const pts = trail.getLatLngs();
        pts.push(latlng);
        if (pts.length > 200) pts.splice(0, pts.length - 200);
        trail.setLatLngs(pts);
        glow.setLatLngs(pts);

        this.map.panTo(latlng, { animate: true, duration: 0.3 });
    }

    // Generate a consistent color from a string
    _hashColor(str) {
        const colors = [
            '#00d4ff', '#e94560', '#ffab00', '#00e676',
            '#7c4dff', '#ff6d00', '#00bcd4', '#e040fb',
            '#69f0ae', '#ff4081'
        ];
        let hash = 0;
        for (let i = 0; i < str.length; i++) {
            hash = ((hash << 5) - hash) + str.charCodeAt(i);
            hash |= 0;
        }
        return colors[Math.abs(hash) % colors.length];
    }

    removeMarker(src) {
        [src, src + '_glow'].forEach(key => {
            if (this.trails[key]) {
                this.map.removeLayer(this.trails[key]);
                delete this.trails[key];
            }
        });
        if (this.markers[src]) {
            this.map.removeLayer(this.markers[src]);
            delete this.markers[src];
        }
    }

    clearAll() {
        Object.keys(this.markers).forEach(src => this.removeMarker(src));
    }

    setCenter(lat, lng) {
        if (this.map) {
            this.map.setView([lat, lng], this.map.getZoom());
        }
    }

    destroy() {
        this.clearAll();
        if (this.map) {
            this.map.remove();
            this.map = null;
        }
    }
}

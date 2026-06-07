#pragma once
#include <cstdint>
#include <string>
#include <chrono>
#include <thread>

struct AppConfig {
    // ── Network ──
    std::string udp_bind_addr = "0.0.0.0";
    uint16_t udp_port = 9500;
    size_t udp_buffer_size = 65535;
    int udp_recv_timeout_ms = 1000;

    // ── WebSocket / HTTP ──
    uint16_t ws_port = 9000;
    uint16_t http_port = 9001;
    std::string ws_bind_addr = "0.0.0.0";

    // ── Threading ──
    size_t worker_threads = std::thread::hardware_concurrency();

    // ── Protocol ──
    size_t max_packet_size = 4096;
    uint32_t sync_word = 0xAA55AA55;

    // ── Peer Discovery (Group Networking) ──
    std::string system_id;
    std::string group_id = "default";
    std::string system_name;
    uint16_t discovery_port = 9502;
    int discovery_interval_ms = 3000;
    int peer_timeout_ms = 15000;

    // ── Frontend ──
    std::string frontend_root = "./frontend";

    // ── Log ──
    std::string log_level = "info";
    std::string log_file = "ctsim.log";

    static AppConfig& instance() {
        static AppConfig cfg;
        return cfg;
    }
};

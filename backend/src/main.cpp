#include "config.h"
#include "network/udp_receiver.h"
#include "network/ws_server.h"
#include "network/http_server.h"
#include "network/peer_discovery.h"
#include "core/pipeline.h"
#include "protocol/decoder.h"
#include "protocol/encoder.h"
#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <nlohmann/json.hpp>
#include <csignal>
#include <atomic>
#include <memory>
#include <vector>
#include <thread>
#include <cstdlib>
#include <string>

using json = nlohmann::json;

std::atomic<bool> g_running{true};

void signal_handler(int) {
    spdlog::info("Shutdown signal received");
    g_running = false;
}

static std::string get_hostname() {
    char buf[256];
    if (gethostname(buf, sizeof(buf)) == 0) {
        buf[sizeof(buf) - 1] = '\0';
        return buf;
    }
    return "unknown";
}

static std::string generate_system_id() {
    auto now = std::chrono::system_clock::now();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                  now.time_since_epoch()).count();
    return "sys-" + std::to_string(ms % 10000000);
}

json decoded_to_json(const DecodedPacket& pkt) {
    json j;
    j["type"] = static_cast<uint16_t>(pkt.type);
    j["sequence"] = pkt.sequence;
    j["timestamp"] = pkt.timestamp;
    j["source"] = pkt.source_addr;

    if (auto* pos = std::get_if<PositionData>(&pkt.payload)) {
        j["data_type"] = "position";
        j["latitude"] = pos->latitude;
        j["longitude"] = pos->longitude;
        j["altitude"] = pos->altitude;
        j["speed"] = pos->speed;
        j["heading"] = pos->heading;
        j["fix_quality"] = pos->fix_quality;
    } else if (auto* st = std::get_if<StatusData>(&pkt.payload)) {
        j["data_type"] = "status";
        j["device_id"] = st->device_id;
        j["mode"] = st->mode;
        j["temperature"] = st->temperature;
        j["voltage"] = st->voltage;
        j["errors"] = st->errors;
        if (!st->metrics.empty()) {
            j["metrics"] = json::object();
            for (auto& [k, v] : st->metrics) {
                j["metrics"][k] = v;
            }
        }
    } else if (std::holds_alternative<std::monostate>(pkt.payload)) {
        j["data_type"] = "heartbeat";
    } else {
        j["data_type"] = "raw";
    }

    return j;
}

int main(int /*argc*/, char* /*argv*/[]) {
    auto& cfg = AppConfig::instance();

    // ── Init logging ──
    auto console = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
    auto file = std::make_shared<spdlog::sinks::basic_file_sink_mt>(cfg.log_file, true);
    std::vector<spdlog::sink_ptr> sinks{console, file};
    auto logger = std::make_shared<spdlog::logger>("ctsim", sinks.begin(), sinks.end());
    spdlog::set_default_logger(logger);
    spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] [%t] %v");
    spdlog::set_level(spdlog::level::info);
    spdlog::flush_on(spdlog::level::info);

    spdlog::info("╔══════════════════════════════════╗");
    spdlog::info("║   CTSimulation v{}          ║", "1.0.0");
    spdlog::info("╚══════════════════════════════════╝");

    // ── Auto-configure system identity ──
    if (cfg.system_id.empty()) {
        cfg.system_id = generate_system_id();
    }
    if (cfg.system_name.empty()) {
        cfg.system_name = get_hostname();
    }
    spdlog::info("System identity: {} (name={}, group={})",
                 cfg.system_id, cfg.system_name, cfg.group_id);

    // ── Signal handling ──
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    // ── WebSocket server ──
    WsService ws_service(cfg.ws_bind_addr, cfg.ws_port);

    // ── Pipeline (thread pool) ──
    DataPipeline pipeline(cfg.worker_threads);

    // ── HTTP server (static files) ──
    HttpServer http_server(cfg.ws_bind_addr, cfg.http_port, cfg.frontend_root,
                           [&]() { return cfg.ws_port; });

    // ── Peer Discovery ──
    PeerDiscovery discovery(cfg.system_id, cfg.group_id, cfg.system_name,
                            cfg.discovery_port, cfg.ws_port, cfg.http_port,
                            cfg.discovery_interval_ms, cfg.peer_timeout_ms);

    // Forward decoded data + peer info to WebSocket clients
    pipeline.on_decoded([&](const DecodedPacket& pkt) {
        json j = decoded_to_json(pkt);
        j["client_count"] = ws_service.client_count();
        j["system_id"] = cfg.system_id;
        j["group_id"] = cfg.group_id;
        ws_service.broadcast(j.dump());
    });

    // Broadcast peer list changes to WebSocket clients
    discovery.set_peer_list_callback([&](const std::vector<PeerInfo>& peers) {
        json j;
        j["data_type"] = "peer_list";
        j["client_count"] = ws_service.client_count();
        j["peers"] = json::array();
        for (const auto& p : peers) {
            json pj;
            pj["system_id"] = p.system_id;
            pj["group_id"] = p.group_id;
            pj["system_name"] = p.system_name;
            pj["ip"] = p.ip;
            pj["ws_port"] = p.ws_port;
            pj["http_port"] = p.http_port;
            pj["online"] = p.online;
            j["peers"].push_back(pj);
        }
        ws_service.broadcast(j.dump());
    });

    // ── UDP receiver ──
    UdpReceiver udp_recv(cfg.udp_bind_addr, cfg.udp_port, cfg.udp_buffer_size);
    udp_recv.start([&](std::vector<uint8_t> data, std::string addr) {
        pipeline.feed_raw(std::move(data), std::move(addr));
    });

    // ── Start services ──
    pipeline.start();
    spdlog::info("DP: pipeline started");
    ws_service.start();
    spdlog::info("DP: ws started");
    discovery.start();
    spdlog::info("DP: discovery started");
    http_server.start();
    spdlog::info("DP: http started");

    spdlog::info("System ready — UDP :{} | WS :{} | HTTP :{} | Discovery :{} | Workers {}",
                 cfg.udp_port, cfg.ws_port, cfg.http_port, cfg.discovery_port, cfg.worker_threads);
    spdlog::info("Frontend: open http://localhost:{}/", cfg.http_port);

    // ── Main loop ──
    spdlog::info("DP: entering main loop");
    while (g_running) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    // ── Shutdown ──
    spdlog::info("Shutting down...");
    udp_recv.stop();
    discovery.stop();
    pipeline.stop();
    http_server.stop();
    ws_service.stop();
    spdlog::info("Goodbye.");
    return 0;
}

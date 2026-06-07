#include "peer_discovery.h"
#include <spdlog/spdlog.h>
#include <cstring>
#include <sstream>
#include <algorithm>

PeerDiscovery::PeerDiscovery(const std::string& system_id, const std::string& group_id,
                             const std::string& system_name, uint16_t discovery_port,
                             uint16_t ws_port, uint16_t http_port,
                             int heartbeat_ms, int peer_timeout_ms)
    : system_id_(system_id)
    , group_id_(group_id)
    , system_name_(system_name)
    , discovery_port_(discovery_port)
    , ws_port_(ws_port)
    , http_port_(http_port)
    , heartbeat_ms_(heartbeat_ms)
    , peer_timeout_ms_(peer_timeout_ms)
{
}

PeerDiscovery::~PeerDiscovery() {
    stop();
}

void PeerDiscovery::start() {
    if (running_) return;
    running_ = true;

    socket_ = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socket_ == INVALID_SOCKET) {
        spdlog::error("PeerDiscovery: socket() failed: {}", ::WSAGetLastError());
        running_ = false;
        return;
    }

    int broadcast_enable = 1;
    ::setsockopt(socket_, SOL_SOCKET, SO_BROADCAST,
                 (const char*)&broadcast_enable, sizeof(broadcast_enable));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(discovery_port_);
    addr.sin_addr.s_addr = INADDR_ANY;

    int reuse = 1;
    ::setsockopt(socket_, SOL_SOCKET, SO_REUSEADDR,
                 (const char*)&reuse, sizeof(reuse));

    if (::bind(socket_, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        spdlog::error("PeerDiscovery: bind() failed on port {}: {}",
                      discovery_port_, ::WSAGetLastError());
        ::closesocket(socket_);
        socket_ = INVALID_SOCKET;
        running_ = false;
        return;
    }

    // Non-blocking for recv
    u_long mode = 1;
    ::ioctlsocket(socket_, FIONBIO, &mode);

    broadcast_thread_ = std::thread(&PeerDiscovery::broadcast_loop, this);
    recv_thread_ = std::thread(&PeerDiscovery::recv_loop, this);

    spdlog::info("PeerDiscovery started on UDP :{} (system_id={}, group={}, name={})",
                 discovery_port_, system_id_, group_id_, system_name_);
}

void PeerDiscovery::stop() {
    if (!running_.exchange(false)) return;
    if (socket_ != INVALID_SOCKET) {
        ::closesocket(socket_);
        socket_ = INVALID_SOCKET;
    }
    if (broadcast_thread_.joinable()) broadcast_thread_.join();
    if (recv_thread_.joinable()) recv_thread_.join();
    spdlog::info("PeerDiscovery stopped");
}

void PeerDiscovery::broadcast_loop() {
    sockaddr_in broadcast_addr{};
    broadcast_addr.sin_family = AF_INET;
    broadcast_addr.sin_port = htons(discovery_port_);
    broadcast_addr.sin_addr.s_addr = ::inet_addr("255.255.255.255");

    while (running_) {
        // Format: CTS_DISC|sys_id|group|name|ws_port|http_port
        std::string packet = "CTS_DISC|" + system_id_ + "|" + group_id_ + "|"
                           + system_name_ + "|" + std::to_string(ws_port_) + "|"
                           + std::to_string(http_port_);

        int sent = ::sendto(socket_, packet.c_str(), (int)packet.size(), 0,
                           (sockaddr*)&broadcast_addr, sizeof(broadcast_addr));
        if (sent == SOCKET_ERROR) {
            int err = ::WSAGetLastError();
            if (err != WSAEWOULDBLOCK) {
                spdlog::debug("PeerDiscovery: broadcast send error: {}", err);
            }
        }

        // Sleep between heartbeats
        for (int i = 0; i < 10 && running_; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(heartbeat_ms_ / 10));
        }
    }
}

void PeerDiscovery::recv_loop() {
    char buf[2048];
    sockaddr_in sender{};
    int sender_len = sizeof(sender);

    auto last_cleanup = std::chrono::steady_clock::now();

    while (running_) {
        int n = ::recvfrom(socket_, buf, sizeof(buf) - 1, 0,
                          (sockaddr*)&sender, &sender_len);
        if (n > 0) {
            buf[n] = '\0';
            std::string sender_ip = ::inet_ntoa(sender.sin_addr);
            handle_discovery_packet(std::string(buf, n), sender_ip);
        } else if (n == SOCKET_ERROR) {
            int err = ::WSAGetLastError();
            if (err != WSAEWOULDBLOCK) {
                if (err == WSAEINTR || err == WSAENOTSOCK) break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }

        // Cleanup expired peers every 3 seconds
        auto now = std::chrono::steady_clock::now();
        if (now - last_cleanup > std::chrono::seconds(3)) {
            cleanup_peers();
            last_cleanup = now;
        }
    }
}

void PeerDiscovery::handle_discovery_packet(const std::string& data, const std::string& sender_ip) {
    // Format: CTS_DISC|sys_id|group|name|ws_port|http_port
    if (data.find("CTS_DISC|") != 0) return;

    std::vector<std::string> parts;
    std::istringstream ss(data);
    std::string part;
    while (std::getline(ss, part, '|')) {
        parts.push_back(part);
    }

    if (parts.size() < 6) return;

    const auto& sys_id = parts[1];
    const auto& group = parts[2];
    const auto& name = parts[3];
    uint16_t ws_port = static_cast<uint16_t>(std::stoi(parts[4]));
    uint16_t http_port = static_cast<uint16_t>(std::stoi(parts[5]));

    // Ignore our own heartbeat
    if (sys_id == system_id_) return;

    auto now = std::chrono::steady_clock::now();

    std::lock_guard<std::mutex> lock(peers_mutex_);
    auto it = peers_.find(sys_id);
    if (it == peers_.end()) {
        spdlog::info("PeerDiscovery: new peer {} ({} @ {}:{}, group={})",
                     name, sys_id, sender_ip, ws_port, group);
    }

    PeerInfo& peer = peers_[sys_id];
    peer.system_id = sys_id;
    peer.group_id = group;
    peer.system_name = name;
    peer.ip = sender_ip;
    peer.ws_port = ws_port;
    peer.http_port = http_port;
    peer.last_seen = now;
    peer.online = true;

    notify_peer_list();
}

void PeerDiscovery::cleanup_peers() {
    auto now = std::chrono::steady_clock::now();
    bool changed = false;

    std::lock_guard<std::mutex> lock(peers_mutex_);
    for (auto& [id, peer] : peers_) {
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                           now - peer.last_seen).count();
        if (peer.online && elapsed > peer_timeout_ms_) {
            peer.online = false;
            changed = true;
            spdlog::info("PeerDiscovery: peer {} ({}) went offline", peer.system_name, id);
        }
    }

    if (changed) notify_peer_list();
}

void PeerDiscovery::notify_peer_list() {
    if (peer_list_cb_) {
        peer_list_cb_(get_peers());
    }
}

std::vector<PeerInfo> PeerDiscovery::get_peers() const {
    std::lock_guard<std::mutex> lock(peers_mutex_);
    std::vector<PeerInfo> result;
    for (const auto& [id, peer] : peers_) {
        result.push_back(peer);
    }
    return result;
}

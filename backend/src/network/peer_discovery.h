#pragma once
#include <winsock2.h>
#include <string>
#include <vector>
#include <map>
#include <mutex>
#include <atomic>
#include <thread>
#include <functional>
#include <chrono>

struct PeerInfo {
    std::string system_id;
    std::string group_id;
    std::string system_name;
    std::string ip;
    uint16_t ws_port = 9000;
    uint16_t http_port = 9001;
    std::chrono::steady_clock::time_point last_seen;
    bool online = true;
};

class PeerDiscovery {
public:
    using PeerListCallback = std::function<void(const std::vector<PeerInfo>&)>;

    PeerDiscovery(const std::string& system_id, const std::string& group_id,
                  const std::string& system_name, uint16_t discovery_port,
                  uint16_t ws_port, uint16_t http_port,
                  int heartbeat_ms = 3000, int peer_timeout_ms = 15000);
    ~PeerDiscovery();

    PeerDiscovery(const PeerDiscovery&) = delete;
    PeerDiscovery& operator=(const PeerDiscovery&) = delete;

    void start();
    void stop();
    std::vector<PeerInfo> get_peers() const;
    void set_peer_list_callback(PeerListCallback cb) { peer_list_cb_ = std::move(cb); }

private:
    void broadcast_loop();
    void recv_loop();
    void handle_discovery_packet(const std::string& data, const std::string& sender_ip);
    void cleanup_peers();
    void notify_peer_list();

    std::string system_id_;
    std::string group_id_;
    std::string system_name_;
    uint16_t discovery_port_;
    uint16_t ws_port_;
    uint16_t http_port_;
    int heartbeat_ms_;
    int peer_timeout_ms_;

    SOCKET socket_ = INVALID_SOCKET;
    std::atomic<bool> running_{false};
    std::thread broadcast_thread_;
    std::thread recv_thread_;

    mutable std::mutex peers_mutex_;
    std::map<std::string, PeerInfo> peers_;
    PeerListCallback peer_list_cb_;
};

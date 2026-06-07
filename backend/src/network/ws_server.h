#pragma once
#include <websocketpp/config/asio_no_tls.hpp>
#include <websocketpp/server.hpp>
#include <functional>
#include <string>
#include <mutex>
#include <set>
#include <atomic>
#include <thread>

using WsServer = websocketpp::server<websocketpp::config::asio>;

class WsService {
public:
    using MessageCallback = std::function<void(const std::string&, websocketpp::connection_hdl)>;

    WsService(const std::string& bind_addr, uint16_t port);
    ~WsService();

    WsService(const WsService&) = delete;
    WsService& operator=(const WsService&) = delete;

    void start();
    void stop();

    // Broadcast JSON to all clients
    void broadcast(const std::string& json_data);

    // Send to specific client
    void send(websocketpp::connection_hdl hdl, const std::string& data);

    // Register incoming message handler
    void on_message(MessageCallback cb) { msg_callback_ = std::move(cb); }

    size_t client_count() const;

private:
    void on_open(websocketpp::connection_hdl hdl);
    void on_close(websocketpp::connection_hdl hdl);
    void on_message_internal(websocketpp::connection_hdl hdl, WsServer::message_ptr msg);

    WsServer server_;
    std::string bind_addr_;
    uint16_t port_;
    std::thread server_thread_;
    std::atomic<bool> running_{false};

    mutable std::mutex clients_mutex_;
    std::set<websocketpp::connection_hdl, std::owner_less<websocketpp::connection_hdl>> clients_;

    MessageCallback msg_callback_;
};

#include "ws_server.h"
#include <spdlog/spdlog.h>

WsService::WsService(const std::string& bind_addr, uint16_t port)
    : bind_addr_(bind_addr), port_(port)
{
    server_.init_asio();
    server_.set_open_handler(std::bind(&WsService::on_open, this, std::placeholders::_1));
    server_.set_close_handler(std::bind(&WsService::on_close, this, std::placeholders::_1));
    server_.set_message_handler(std::bind(&WsService::on_message_internal, this,
                                          std::placeholders::_1, std::placeholders::_2));
    server_.set_reuse_addr(true);
}

WsService::~WsService() {
    stop();
}

void WsService::start() {
    if (running_) return;
    running_ = true;

    server_.listen(asio::ip::make_address(bind_addr_), port_);
    server_.start_accept();

    server_thread_ = std::thread([this]() {
        try {
            server_.run();
        } catch (const std::exception& e) {
            spdlog::error("WebSocket server error: {}", e.what());
        }
    });

    spdlog::info("WebSocket server started on {}:{}", bind_addr_, port_);
}

void WsService::stop() {
    if (!running_.exchange(false)) return;
    try {
        server_.stop_listening();
        {
            std::lock_guard<std::mutex> lock(clients_mutex_);
            for (auto& hdl : clients_) {
                server_.close(hdl, websocketpp::close::status::going_away, "Server shutdown");
            }
            clients_.clear();
        }
        server_.stop();
    } catch (...) {}
    if (server_thread_.joinable()) server_thread_.join();
    spdlog::info("WebSocket server stopped");
}

void WsService::broadcast(const std::string& json_data) {
    std::lock_guard<std::mutex> lock(clients_mutex_);
    for (auto& hdl : clients_) {
        try {
            server_.send(hdl, json_data, websocketpp::frame::opcode::text);
        } catch (const std::exception& e) {
            spdlog::error("WebSocket broadcast error: {}", e.what());
        }
    }
}

void WsService::send(websocketpp::connection_hdl hdl, const std::string& data) {
    try {
        server_.send(hdl, data, websocketpp::frame::opcode::text);
    } catch (const std::exception& e) {
        spdlog::error("WebSocket send error: {}", e.what());
    }
}

size_t WsService::client_count() const {
    std::lock_guard<std::mutex> lock(clients_mutex_);
    return clients_.size();
}

void WsService::on_open(websocketpp::connection_hdl hdl) {
    std::lock_guard<std::mutex> lock(clients_mutex_);
    clients_.insert(hdl);
    spdlog::info("WebSocket client connected (total: {})", clients_.size());
}

void WsService::on_close(websocketpp::connection_hdl hdl) {
    std::lock_guard<std::mutex> lock(clients_mutex_);
    clients_.erase(hdl);
    spdlog::info("WebSocket client disconnected (total: {})", clients_.size());
}

void WsService::on_message_internal(websocketpp::connection_hdl hdl, WsServer::message_ptr msg) {
    if (msg_callback_) {
        msg_callback_(msg->get_payload(), hdl);
    }
}

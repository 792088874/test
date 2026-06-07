#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>
#include <string>
#include <thread>
#include <atomic>
#include <functional>
#include <memory>

class HttpServer {
public:
    using WsPortCallback = std::function<uint16_t()>;

    HttpServer(const std::string& bind_addr, uint16_t port,
               const std::string& doc_root, WsPortCallback ws_port_cb);
    ~HttpServer();

    HttpServer(const HttpServer&) = delete;
    HttpServer& operator=(const HttpServer&) = delete;

    void start();
    void stop();

private:
    void accept_loop();
    void handle_client(SOCKET client_sock);
    std::string read_file(const std::string& path);
    std::string get_mime_type(const std::string& ext);
    std::string build_http_response(int status, const std::string& content_type,
                                    const std::string& body);

    std::string bind_addr_;
    uint16_t port_;
    std::string doc_root_;
    SOCKET listen_socket_{INVALID_SOCKET};
    std::thread server_thread_;
    std::atomic<bool> running_{false};
    WsPortCallback ws_port_cb_;
    bool wsa_started_{false};
};

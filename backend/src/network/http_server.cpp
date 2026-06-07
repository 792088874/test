#include "http_server.h"
#include <spdlog/spdlog.h>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <cstring>
#include <vector>

namespace fs = std::filesystem;

HttpServer::HttpServer(const std::string& bind_addr, uint16_t port,
                       const std::string& doc_root, WsPortCallback ws_port_cb)
    : bind_addr_(bind_addr)
    , port_(port)
    , doc_root_(doc_root)
    , ws_port_cb_(std::move(ws_port_cb))
{
    WSADATA wsa_data;
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) == 0) {
        wsa_started_ = true;
    }

    listen_socket_ = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listen_socket_ == INVALID_SOCKET) {
        spdlog::error("HTTP: socket() failed: {}", WSAGetLastError());
        return;
    }

    int reuse = 1;
    ::setsockopt(listen_socket_, SOL_SOCKET, SO_REUSEADDR,
                 (const char*)&reuse, sizeof(reuse));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (bind_addr == "0.0.0.0") {
        addr.sin_addr.s_addr = INADDR_ANY;
    } else {
        addr.sin_addr.s_addr = ::inet_addr(bind_addr.c_str());
    }

    if (::bind(listen_socket_, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        spdlog::error("HTTP: bind() failed on {}:{} err={}", bind_addr, port, WSAGetLastError());
        ::closesocket(listen_socket_);
        listen_socket_ = INVALID_SOCKET;
        return;
    }

    if (::listen(listen_socket_, SOMAXCONN) == SOCKET_ERROR) {
        spdlog::error("HTTP: listen() failed: {}", WSAGetLastError());
        ::closesocket(listen_socket_);
        listen_socket_ = INVALID_SOCKET;
        return;
    }

    spdlog::info("HTTP server init on {}:{} (doc root: {})", bind_addr, port, doc_root_);
}

HttpServer::~HttpServer() {
    stop();
    if (wsa_started_) {
        WSACleanup();
    }
}

void HttpServer::start() {
    if (running_) return;
    if (listen_socket_ == INVALID_SOCKET) {
        spdlog::error("HTTP: cannot start, socket not initialized");
        return;
    }
    running_ = true;
    server_thread_ = std::thread(&HttpServer::accept_loop, this);
    spdlog::info("HTTP server listening on {}:{} (doc root: {})",
                 bind_addr_, port_, doc_root_);
}

void HttpServer::stop() {
    running_ = false;
    if (listen_socket_ != INVALID_SOCKET) {
        ::closesocket(listen_socket_);
        listen_socket_ = INVALID_SOCKET;
    }
    if (server_thread_.joinable()) server_thread_.join();
}

void HttpServer::accept_loop() {
    while (running_) {
        fd_set read_fd;
        FD_ZERO(&read_fd);
        FD_SET(listen_socket_, &read_fd);

        timeval timeout{1, 0}; // 1 sec
        int ret = ::select(0, &read_fd, nullptr, nullptr, &timeout);
        if (ret == SOCKET_ERROR) {
            int err = WSAGetLastError();
            if (err == WSAEINTR || err == WSAENOTSOCK) break;
            continue;
        }
        if (ret == 0) continue;

        sockaddr_in client_addr{};
        int addr_len = sizeof(client_addr);
        SOCKET client = ::accept(listen_socket_, (sockaddr*)&client_addr, &addr_len);
        if (client == INVALID_SOCKET) {
            int err = WSAGetLastError();
            if (err == WSAEINTR || err == WSAENOTSOCK) break;
            continue;
        }

        std::thread(&HttpServer::handle_client, this, client).detach();
    }
}

void HttpServer::handle_client(SOCKET client_sock) {
    std::vector<char> buf(16384);
    int n = ::recv(client_sock, buf.data(), (int)buf.size() - 1, 0);
    if (n > 0) {
        buf[n] = '\0';
        std::string request(buf.data());

        std::string method, path, version;
        std::istringstream iss(request);
        iss >> method >> path >> version;

        if (path.empty() || path == "/") path = "/index.html";

        std::string response_body;
        std::string content_type;
        int status = 200;

        if (path == "/api/ws-port") {
            content_type = "application/json";
            response_body = "{\"ws_port\": " + std::to_string(ws_port_cb_()) + "}";
        } else {
            std::string file_path = doc_root_ + path;
            response_body = read_file(file_path);
            if (response_body.empty()) {
                status = 404;
                content_type = "text/html";
                response_body = "<h1>404 Not Found</h1>";
            } else {
                auto ext = fs::path(file_path).extension().string();
                content_type = get_mime_type(ext);
            }
        }

        auto resp = build_http_response(status, content_type, response_body);
        ::send(client_sock, resp.data(), (int)resp.size(), 0);
    }
    ::closesocket(client_sock);
}

std::string HttpServer::read_file(const std::string& path) {
    try {
        if (!fs::exists(path) || fs::is_directory(path)) return {};
        std::ifstream file(path, std::ios::binary);
        if (!file) return {};
        std::ostringstream ss;
        ss << file.rdbuf();
        return ss.str();
    } catch (...) {
        return {};
    }
}

std::string HttpServer::get_mime_type(const std::string& ext) {
    if (ext == ".html") return "text/html; charset=utf-8";
    if (ext == ".css")  return "text/css; charset=utf-8";
    if (ext == ".js")   return "application/javascript; charset=utf-8";
    if (ext == ".json") return "application/json";
    if (ext == ".png")  return "image/png";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".svg")  return "image/svg+xml";
    if (ext == ".ico")  return "image/x-icon";
    return "application/octet-stream";
}

std::string HttpServer::build_http_response(int status, const std::string& content_type,
                                            const std::string& body) {
    std::ostringstream resp;
    std::string status_text = (status == 200) ? "OK" : "Not Found";
    resp << "HTTP/1.1 " << status << " " << status_text << "\r\n"
         << "Content-Type: " << content_type << "\r\n"
         << "Content-Length: " << body.size() << "\r\n"
         << "Connection: close\r\n"
         << "\r\n"
         << body;
    return resp.str();
}

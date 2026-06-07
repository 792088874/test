#include "udp_receiver.h"
#include <spdlog/spdlog.h>
#include <cstring>

UdpReceiver::UdpReceiver(const std::string& bind_addr, uint16_t port, size_t buffer_size)
    : recv_buffer_(buffer_size)
    , bind_addr_(bind_addr)
    , port_(port)
{
    socket_ = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socket_ == INVALID_SOCKET) {
        spdlog::error("UDP receiver: socket() failed: {}", ::WSAGetLastError());
        return;
    }

    int reuse = 1;
    ::setsockopt(socket_, SOL_SOCKET, SO_REUSEADDR, (const char*)&reuse, sizeof(reuse));

    int rcvbuf = 1048576;
    ::setsockopt(socket_, SOL_SOCKET, SO_RCVBUF, (const char*)&rcvbuf, sizeof(rcvbuf));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (bind_addr == "0.0.0.0") {
        addr.sin_addr.s_addr = INADDR_ANY;
    } else {
        addr.sin_addr.s_addr = ::inet_addr(bind_addr.c_str());
    }

    if (::bind(socket_, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        spdlog::error("UDP receiver: bind() failed on {}:{} err={}", bind_addr, port, ::WSAGetLastError());
        ::closesocket(socket_);
        socket_ = INVALID_SOCKET;
        return;
    }

    // Non-blocking mode
    u_long mode = 1;
    ::ioctlsocket(socket_, FIONBIO, &mode);

    spdlog::info("UDP receiver listening on {}:{}", bind_addr, port);
}

UdpReceiver::~UdpReceiver() {
    stop();
}

void UdpReceiver::start(DataCallback callback) {
    if (running_) return;
    data_callback_ = std::move(callback);
    running_ = true;
    recv_thread_ = std::thread(&UdpReceiver::recv_loop, this);
}

void UdpReceiver::stop() {
    running_ = false;
    if (socket_ != INVALID_SOCKET) {
        ::closesocket(socket_);
        socket_ = INVALID_SOCKET;
    }
    if (recv_thread_.joinable()) recv_thread_.join();
}

void UdpReceiver::recv_loop() {
    sockaddr_in sender{};
    int sender_len = sizeof(sender);

    while (running_) {
        int n = ::recvfrom(socket_, (char*)recv_buffer_.data(),
                          (int)recv_buffer_.size(), 0,
                          (sockaddr*)&sender, &sender_len);
        if (n > 0 && data_callback_) {
            char addr_str[64] = {};
            strncpy(addr_str, ::inet_ntoa(sender.sin_addr), sizeof(addr_str) - 1);
            std::vector<uint8_t> data(recv_buffer_.begin(), recv_buffer_.begin() + n);
            data_callback_(std::move(data), addr_str);
        } else if (n == SOCKET_ERROR) {
            int err = ::WSAGetLastError();
            if (err == WSAEWOULDBLOCK || err == WSAETIMEDOUT) {
                // No data available, yield
                std::this_thread::yield();
            } else if (err == WSAEINTR || err == WSAENOTSOCK || err == WSAECONNRESET) {
                break;
            } else {
                // yield on unexpected error to avoid busy-wait
                std::this_thread::yield();
            }
        }
    }
}

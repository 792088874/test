#pragma once
#include <winsock2.h>
#include <windows.h>
#include <thread>
#include <atomic>
#include <functional>
#include <vector>
#include <string>

class UdpReceiver {
public:
    using DataCallback = std::function<void(std::vector<uint8_t>, std::string)>;

    UdpReceiver(const std::string& bind_addr, uint16_t port, size_t buffer_size = 65535);
    ~UdpReceiver();

    UdpReceiver(const UdpReceiver&) = delete;
    UdpReceiver& operator=(const UdpReceiver&) = delete;

    void start(DataCallback callback);
    void stop();
    bool is_running() const { return running_; }

private:
    void recv_loop();

    SOCKET socket_ = INVALID_SOCKET;
    std::vector<uint8_t> recv_buffer_;
    std::thread recv_thread_;
    std::atomic<bool> running_{false};
    DataCallback data_callback_;
    std::string bind_addr_;
    uint16_t port_;
};

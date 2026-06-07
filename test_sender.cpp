// CTSimulation 测试数据发送器
// 编译: g++ -std=c++17 -O2 -o test_sender.exe test_sender.cpp
//        backend/src/protocol/encoder.cpp backend/src/protocol/protocol_def.cpp
//        -Ibackend/src -Ibackend/include -Ideps/spdlog-1.13.0/include -lws2_32
//
// 运行: test_sender.exe [后端IP] [UDP端口] [数据包/秒]

#include "protocol/encoder.h"
#include <winsock2.h>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <thread>
#include <chrono>
#include <cstring>

#pragma comment(lib, "ws2_32.lib")

static SOCKET udp_sock = INVALID_SOCKET;
static sockaddr_in dest{};

bool init_winsock() {
    WSADATA wsa;
    return WSAStartup(MAKEWORD(2, 2), &wsa) == 0;
}

bool open_socket(const char* ip, uint16_t port) {
    udp_sock = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (udp_sock == INVALID_SOCKET) return false;

    dest.sin_family = AF_INET;
    dest.sin_port = htons(port);
    dest.sin_addr.s_addr = ::inet_addr(ip);
    if (dest.sin_addr.s_addr == INADDR_NONE) return false;
    return true;
}

void send_packet(const std::vector<uint8_t>& data) {
    ::sendto(udp_sock, (const char*)data.data(), (int)data.size(), 0,
             (sockaddr*)&dest, sizeof(dest));
}

int main(int argc, char* argv[]) {
    const char* host = argc > 1 ? argv[1] : "127.0.0.1";
    int port = argc > 2 ? std::atoi(argv[2]) : 9500;
    int rate = argc > 3 ? std::atoi(argv[3]) : 10;
    int max_duration = argc > 4 ? std::atoi(argv[4]) : 0;  // 0 = run forever

    if (!init_winsock()) {
        std::fprintf(stderr, "WSAStartup failed\n");
        return 1;
    }
    if (!open_socket(host, port)) {
        std::fprintf(stderr, "Cannot reach %s:%d\n", host, port);
        WSACleanup();
        return 1;
    }

    std::printf("CTSimulation 测试发送器\n");
    std::printf("目标: %s:%d | 速率: %d pkt/s\n\n", host, port, rate);

    // ── 模拟数据: 北京城区绕圈 ──
    // 中心: 39.9042, 116.4074 (天安门)
    // 半径 ~0.02度 (~2km)
    constexpr double center_lat = 39.9042;
    constexpr double center_lon = 116.4074;
    constexpr double radius = 0.02;

    uint32_t seq = 0;
    int count = 0;
    auto next_status = std::chrono::steady_clock::now();

    std::printf("发送中 (Ctrl+C 停止)...\n");

    auto start_time = std::chrono::steady_clock::now();

    while (true) {
        if (max_duration > 0) {
            auto elapsed = std::chrono::steady_clock::now() - start_time;
            if (elapsed >= std::chrono::seconds(max_duration)) break;
        }
        auto now = std::chrono::steady_clock::now();
        double t = now.time_since_epoch().count() / 1e9;

        // ── 位置数据: 沿椭圆路径移动 ──
        double angle = t * 0.3;  // 缓慢旋转
        double lat = center_lat + radius * 1.2 * std::sin(angle);
        double lon = center_lon + radius * std::cos(angle * 1.1);

        // 模拟速度变化 (加/减速)
        double speed = 10.0 + 15.0 * std::sin(t * 0.15);
        double heading = std::fmod(angle * 180.0 / 3.14159, 360.0);

        PositionData pos{lat, lon, 50.0 + 20.0 * std::sin(t * 0.1),
                         (float)speed, (float)heading, 1};

        auto pkt = ProtocolEncoder::encode_position(++seq, pos);
        send_packet(pkt);
        count++;

        // ── 每5秒发送一个心跳 ──
        if (seq % (rate * 5) == 0) {
            auto hb = ProtocolEncoder::encode_heartbeat(seq);
            send_packet(hb);
        }

        // ── 每10秒发送一个状态包 ──
        if (now >= next_status) {
            next_status = now + std::chrono::seconds(10);

            uint8_t status_payload[13]{};
            uint32_t dev_id = 0xA1000001;
            std::memcpy(status_payload, &dev_id, 4);
            uint8_t mode = 3;
            std::memcpy(status_payload + 4, &mode, 1);
            float temp = 35.0f + 10.0f * std::sin(t * 0.05);
            std::memcpy(status_payload + 5, &temp, 4);
            float volt = 12.0f + 0.5f * std::sin(t * 0.1);
            std::memcpy(status_payload + 9, &volt, 4);

            auto st = ProtocolEncoder::encode_raw(PacketType::STATUS, status_payload, 13);
            auto* hdr = reinterpret_cast<ProtocolHeader*>(st.data());
            hdr->sequence = seq;
            hdr->checksum = 0;
            hdr->checksum = ProtocolEncoder::calculate_checksum(st.data(), st.size());
            send_packet(st);
        }

        // ── 状态输出 ──
        if (count % rate == 0) {
            std::printf("\r已发送 %d 包 | 当前位置: %.4f, %.4f | 速度: %.1f m/s 航向: %.0f°",
                       count, lat, lon, speed, heading);
            std::fflush(stdout);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1000 / rate));
    }

    std::printf("\n\n完成: 共发送 %d 个数据包\n", count);

    ::closesocket(udp_sock);
    WSACleanup();
    return 0;
}

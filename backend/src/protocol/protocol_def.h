#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <chrono>
#include <map>
#include <variant>

// ── Protocol Magic Numbers ──
constexpr uint32_t SYNC_WORD = 0xAA55AA55;
constexpr uint16_t PROTOCOL_VERSION = 0x0100;

// ── Packet Types ──
enum class PacketType : uint16_t {
    HEARTBEAT    = 0x0001,
    POSITION     = 0x0002,
    STATUS       = 0x0003,
    COMMAND      = 0x0010,
    RESPONSE     = 0x0011,
    BINARY_BULK  = 0x0100,
    CUSTOM       = 0xFFFF
};

// ── Raw Packet (from wire) ──
struct RawPacket {
    std::vector<uint8_t> data;
    std::string source_addr;
    std::chrono::steady_clock::time_point recv_time;
};

// ── Parsed Packet (headers extracted) ──
struct ParsedPacket {
    bool valid = false;
    PacketType type = PacketType::CUSTOM;
    uint32_t sync_word = 0;
    uint16_t version = 0;
    uint32_t sequence = 0;
    uint32_t timestamp = 0;
    uint16_t payload_len = 0;
    uint16_t checksum = 0;
    std::vector<uint8_t> payload;
    std::string source_addr;
};

// ── Decoded Packet (fully interpreted) ──
struct PositionData {
    double latitude = 0;
    double longitude = 0;
    double altitude = 0;
    float speed = 0;
    float heading = 0;
    uint8_t fix_quality = 0;
};

struct StatusData {
    uint32_t device_id = 0;
    uint8_t mode = 0;
    float temperature = 0;
    float voltage = 0;
    uint32_t errors = 0;
    std::map<std::string, float> metrics;
};

using PayloadVariant = std::variant<
    std::monostate,
    PositionData,
    StatusData,
    std::string,
    std::vector<uint8_t>
>;

struct DecodedPacket {
    bool valid = false;
    PacketType type = PacketType::CUSTOM;
    uint32_t sequence = 0;
    uint32_t timestamp = 0;
    std::string source_addr;
    PayloadVariant payload;
};

// ── Wire Protocol Layout ──
#pragma pack(push, 1)
struct ProtocolHeader {
    uint32_t sync;       // SYNC_WORD
    uint16_t version;    // PROTOCOL_VERSION
    uint16_t type;       // PacketType
    uint32_t sequence;   // incrementing
    uint32_t timestamp;  // unix seconds
    uint16_t payload_len;
    uint16_t checksum;   // CRC-16 of header + payload
};
#pragma pack(pop)

static_assert(sizeof(ProtocolHeader) == 20, "ProtocolHeader must be packed");

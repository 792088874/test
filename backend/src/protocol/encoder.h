#pragma once
#include "protocol_def.h"
#include <vector>

class ProtocolEncoder {
public:
    static std::vector<uint8_t> encode(const DecodedPacket& packet);
    static std::vector<uint8_t> encode_raw(PacketType type, const uint8_t* payload, uint16_t payload_len);

    static std::vector<uint8_t> encode_heartbeat(uint32_t sequence);
    static std::vector<uint8_t> encode_position(uint32_t sequence, const PositionData& pos);
    static std::vector<uint8_t> encode_command(uint32_t sequence, uint8_t cmd_id, const std::vector<uint8_t>& params);

public:
    static uint16_t calculate_checksum(const uint8_t* data, size_t len);
};

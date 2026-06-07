#include "encoder.h"
#include <cstring>
#include <ctime>
#include <spdlog/spdlog.h>

static uint16_t crc16_ccitt(const uint8_t* data, size_t len) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; ++i) {
        crc ^= static_cast<uint16_t>(data[i]) << 8;
        for (int j = 0; j < 8; ++j) {
            if (crc & 0x8000)
                crc = (crc << 1) ^ 0x1021;
            else
                crc <<= 1;
        }
    }
    return crc;
}

uint16_t ProtocolEncoder::calculate_checksum(const uint8_t* data, size_t len) {
    return crc16_ccitt(data, len);
}

std::vector<uint8_t> ProtocolEncoder::encode_raw(PacketType type, const uint8_t* payload, uint16_t payload_len) {
    std::vector<uint8_t> buf(sizeof(ProtocolHeader) + payload_len);
    auto* hdr = reinterpret_cast<ProtocolHeader*>(buf.data());
    hdr->sync = SYNC_WORD;
    hdr->version = PROTOCOL_VERSION;
    hdr->type = static_cast<uint16_t>(type);
    hdr->sequence = 0;
    hdr->timestamp = static_cast<uint32_t>(::time(nullptr));
    hdr->payload_len = payload_len;
    if (payload_len > 0) {
        std::memcpy(buf.data() + sizeof(ProtocolHeader), payload, payload_len);
    }
    hdr->checksum = 0;
    hdr->checksum = crc16_ccitt(buf.data(), buf.size());
    return buf;
}

std::vector<uint8_t> ProtocolEncoder::encode(const DecodedPacket& packet) {
    // Re-encode from decoded — typically used for forwarding
    // This is a generic fallback
    if (auto* pos = std::get_if<PositionData>(&packet.payload)) {
        return encode_position(packet.sequence, *pos);
    }
    // TODO: handle other types
    return {};
}

std::vector<uint8_t> ProtocolEncoder::encode_heartbeat(uint32_t /*sequence*/) {
    return encode_raw(PacketType::HEARTBEAT, nullptr, 0);
}

std::vector<uint8_t> ProtocolEncoder::encode_position(uint32_t sequence, const PositionData& pos) {
    uint8_t payload[33]{};
    std::memcpy(payload, &pos.latitude, 8);
    std::memcpy(payload + 8, &pos.longitude, 8);
    std::memcpy(payload + 16, &pos.altitude, 8);
    std::memcpy(payload + 24, &pos.speed, 4);
    std::memcpy(payload + 28, &pos.heading, 4);
    payload[32] = pos.fix_quality;

    auto buf = encode_raw(PacketType::POSITION, payload, 33);
    auto* hdr = reinterpret_cast<ProtocolHeader*>(buf.data());
    hdr->sequence = sequence;
    hdr->checksum = 0;
    hdr->checksum = crc16_ccitt(buf.data(), buf.size());
    return buf;
}

std::vector<uint8_t> ProtocolEncoder::encode_command(uint32_t sequence, uint8_t cmd_id, const std::vector<uint8_t>& params) {
    std::vector<uint8_t> payload = {cmd_id};
    payload.insert(payload.end(), params.begin(), params.end());

    auto buf = encode_raw(PacketType::COMMAND, payload.data(), static_cast<uint16_t>(payload.size()));
    auto* hdr = reinterpret_cast<ProtocolHeader*>(buf.data());
    hdr->sequence = sequence;
    hdr->checksum = 0;
    hdr->checksum = crc16_ccitt(buf.data(), buf.size());
    return buf;
}

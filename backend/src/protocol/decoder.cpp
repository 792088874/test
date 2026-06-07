#include "decoder.h"
#include <spdlog/spdlog.h>
#include <cstring>

// Simple CRC-16 (CCITT)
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

uint16_t ProtocolDecoder::calculate_checksum(const uint8_t* data, size_t len) {
    return crc16_ccitt(data, len);
}

bool ProtocolDecoder::verify_checksum(const ProtocolHeader& hdr, const uint8_t* payload) {
    // Temporarily zero out checksum field for calculation
    ProtocolHeader tmp = hdr;
    tmp.checksum = 0;
    uint16_t expected = crc16_ccitt(reinterpret_cast<const uint8_t*>(&tmp), sizeof(ProtocolHeader));
    if (hdr.payload_len > 0) {
        std::vector<uint8_t> buf(sizeof(ProtocolHeader) + hdr.payload_len);
        std::memcpy(buf.data(), &tmp, sizeof(ProtocolHeader));
        std::memcpy(buf.data() + sizeof(ProtocolHeader), payload, hdr.payload_len);
        expected = crc16_ccitt(buf.data(), buf.size());
    }
    return expected == hdr.checksum;
}

ParsedPacket ProtocolDecoder::parse(const RawPacket& raw) {
    ParsedPacket result;
    if (raw.data.size() < sizeof(ProtocolHeader)) {
        spdlog::debug("Decoder: packet too small ({} bytes)", raw.data.size());
        return result;
    }

    const auto& hdr = *reinterpret_cast<const ProtocolHeader*>(raw.data.data());

    if (hdr.sync != SYNC_WORD) {
        spdlog::debug("Decoder: bad sync word 0x{:08X}", hdr.sync);
        return result;
    }

    size_t expected = sizeof(ProtocolHeader) + hdr.payload_len;
    if (raw.data.size() < expected) {
        spdlog::debug("Decoder: truncated packet (have {} need {})", raw.data.size(), expected);
        return result;
    }

    const uint8_t* payload_ptr = raw.data.data() + sizeof(ProtocolHeader);

    if (!verify_checksum(hdr, payload_ptr)) {
        spdlog::debug("Decoder: checksum mismatch");
        return result;
    }

    result.valid = true;
    result.sync_word = hdr.sync;
    result.version = hdr.version;
    result.type = static_cast<PacketType>(hdr.type);
    result.sequence = hdr.sequence;
    result.timestamp = hdr.timestamp;
    result.payload_len = hdr.payload_len;
    result.checksum = hdr.checksum;
    result.payload.assign(payload_ptr, payload_ptr + hdr.payload_len);
    result.source_addr = raw.source_addr;

    return result;
}

DecodedPacket ProtocolDecoder::decode(const ParsedPacket& parsed) {
    DecodedPacket result;
    if (!parsed.valid) return result;

    result.valid = true;
    result.type = parsed.type;
    result.sequence = parsed.sequence;
    result.timestamp = parsed.timestamp;
    result.source_addr = parsed.source_addr;

    switch (parsed.type) {
        case PacketType::POSITION:
            result.payload = decode_position(parsed.payload.data(), parsed.payload_len);
            break;
        case PacketType::STATUS:
            result.payload = decode_status(parsed.payload.data(), parsed.payload_len);
            break;
        case PacketType::HEARTBEAT:
            result.payload = std::monostate{};
            break;
        default:
            result.payload = parsed.payload;
            break;
    }

    return result;
}

PositionData ProtocolDecoder::decode_position(const uint8_t* data, uint16_t len) {
    PositionData pos{};
    if (len < 24) return pos;

    // Wire format: lat(8), lon(8), alt(8), speed(4), heading(4), fix(1)
    double lat, lon, alt;
    float spd, hdg;
    std::memcpy(&lat, data, 8);
    std::memcpy(&lon, data + 8, 8);
    std::memcpy(&alt, data + 16, 8);
    std::memcpy(&spd, data + 24, 4);
    std::memcpy(&hdg, data + 28, 4);
    pos.latitude = lat;
    pos.longitude = lon;
    pos.altitude = alt;
    pos.speed = spd;
    pos.heading = hdg;
    if (len >= 33) pos.fix_quality = data[32];

    return pos;
}

StatusData ProtocolDecoder::decode_status(const uint8_t* data, uint16_t len) {
    StatusData st{};
    if (len < 13) return st;

    uint32_t device_id;
    std::memcpy(&device_id, data, 4);
    st.device_id = device_id;
    st.mode = data[4];
    std::memcpy(&st.temperature, data + 5, 4);
    std::memcpy(&st.voltage, data + 9, 4);
    st.errors = (len >= 17) ? 0 : 0;
    if (len >= 17) {
        std::memcpy(&st.errors, data + 13, 4);
    }

    // Optional K-V metrics after fixed fields
    size_t fixed_size = (len >= 17) ? 17 : 13;
    size_t offset = fixed_size;
    while (offset + 4 < len) {
        uint16_t key_len;
        float val;
        std::memcpy(&key_len, data + offset, 2);
        if (offset + 2 + key_len + 4 > len) break;
        std::string key(reinterpret_cast<const char*>(data + offset + 2), key_len);
        std::memcpy(&val, data + offset + 2 + key_len, 4);
        st.metrics[key] = val;
        offset += 2 + key_len + 4;
    }

    return st;
}

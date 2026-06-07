#pragma once
#include "protocol_def.h"
#include <memory>

class ProtocolDecoder {
public:
    static ParsedPacket parse(const RawPacket& raw);
    static DecodedPacket decode(const ParsedPacket& parsed);

private:
    static uint16_t calculate_checksum(const uint8_t* data, size_t len);
    static PositionData decode_position(const uint8_t* payload, uint16_t len);
    static StatusData decode_status(const uint8_t* payload, uint16_t len);
    static bool verify_checksum(const ProtocolHeader& hdr, const uint8_t* payload);
};

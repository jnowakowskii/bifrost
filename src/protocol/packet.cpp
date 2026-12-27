#include "protocol/packet.hpp"

#include <cstdint>
#include <optional>
#include <stdexcept>

namespace bifrost::protocol {

std::vector<uint8_t> serialize(const PacketHeader& header, std::span<const uint8_t> payload) {
    if (payload.size() > kMaxPayloadSize) {
        throw std::invalid_argument("payload cannot exceed max size");
    }

    auto length = static_cast<uint16_t>(payload.size());

    std::vector<uint8_t> out;
    out.reserve(kHeaderSize + payload.size());


    out.push_back(kMagic);
    out.push_back(static_cast<uint8_t>(header.type));
    // big endian
    out.push_back(static_cast<uint8_t>((length >> 8) & 0xFF)); // msb
    out.push_back(static_cast<uint8_t>(length & 0xFF));        // lsb
    for (int i = 24; i >= 0; i -= 8) {
        out.push_back(static_cast<uint8_t>((header.seq >> i) & 0xFF)); // 24 16 8 0
    }
    out.insert(out.end(), payload.begin(), payload.end());

    return out;
}

std::optional<ParsedPacket> deserialize(std::span<const uint8_t> raw) {
    if (raw.size() < kHeaderSize) {
        return std::nullopt;
    }
    if (raw[0] != kMagic) {
        return std::nullopt;
    }

    auto type = static_cast<PacketType>(raw[1]);
    switch (type) {
    case PacketType::Meta:
    case PacketType::Data:
    case PacketType::Ack:
    case PacketType::Fin:
        break;
    default:
        return std::nullopt;
    }

    uint16_t length =
        static_cast<uint16_t>((static_cast<uint16_t>(raw[2]) << 8) | static_cast<uint16_t>(raw[3]));
    if ((length > kMaxPayloadSize) || (raw.size() != (kHeaderSize + length))) {
        return std::nullopt;
    }

    uint32_t seq = 0;
    for (std::size_t i = 4; i < 8; i++) { // raw[4..7]
        seq = (seq << 8) | raw[i];        // big endian
    }

    return ParsedPacket{PacketHeader{type, length, seq}, raw.subspan(kHeaderSize, length)};
}

} // namespace bifrost::protocol
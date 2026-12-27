#include "protocol/packet.hpp"

#include <cstdint>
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


} // namespace bifrost::protocol
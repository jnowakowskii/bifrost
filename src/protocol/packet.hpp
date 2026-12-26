#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace bifrost::protocol {

inline constexpr uint8_t kMagic = 0xBF;
inline constexpr std::size_t kHeaderSize = 8;
inline constexpr std::size_t kMaxPayloadSize = 1200;
inline constexpr std::size_t kMaxPacketSize = kHeaderSize + kMaxPayloadSize;

enum class PacketType : uint8_t {
    Meta = 1, // metadata
    Data = 2, // data
    Ack = 3,  // acknowledgement
    Fin = 4   // finish
};

struct PacketHeader {
    PacketType type;
    uint16_t payloadLength;
    uint32_t seq;
};

struct ParsedPacket {
    PacketHeader header;
    std::span<const uint8_t> payload;
};

std::vector<uint8_t> serialize(const PacketHeader& header, std::span<const uint8_t> payload = {});
std::optional<ParsedPacket> deserialize(std::span<const uint8_t> raw);


} // namespace bifrost::protocol
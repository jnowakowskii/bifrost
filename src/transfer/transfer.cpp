#include "transfer/transfer.hpp"
#include "net/udp_socket.hpp"
#include "protocol/packet.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <span>
#include <stdexcept>

namespace bifrost::transfer {

namespace prot = bifrost::protocol;

constexpr auto kAckTimeout = std::chrono::milliseconds(200);
constexpr int kMaxRetries = 10;


void sendAndWaitForAck(bifrost::net::UDPSocket& socket, const asio::ip::udp::endpoint& target,
                       std::span<const uint8_t> packet, uint32_t expectedSeq) {

    std::array<uint8_t, prot::kMaxPacketSize> ackBuffer{};
    asio::ip::udp::endpoint from;

    for (int attempt = 0; attempt < kMaxRetries; attempt++) {
        socket.sendTo(packet, target);
        auto received = socket.receiveFromWithTimeout(ackBuffer, from, kAckTimeout);

        if (!received) {
            continue;
        }

        auto ack = prot::deserialize(std::span<const uint8_t>(
            ackBuffer.data(), *received)); // *received to get number from optional
        if (ack && (ack->header.type == prot::PacketType::Ack) &&
            (ack->header.seq == expectedSeq)) {
            return;
        }
    }

    throw std::runtime_error("transfer timed out waiting for ack");
}

void sendFile(const std::filesystem::path& filepath, const std::string& host, uint16_t port) {
    std::ifstream file(filepath, std::ios::binary);

    if (!file) {
        throw std::runtime_error("cannot open file");
    }
    std::string fileName = filepath.filename().string();
    uint64_t fileSize = std::filesystem::file_size(filepath);

    asio::io_context io;
    bifrost::net::UDPSocket socket(io);
    asio::ip::udp::endpoint target(asio::ip::make_address(host), port);

    std::string meta = fileName + "\n" + std::to_string(fileSize);
    std::span<const uint8_t> metaBytes(reinterpret_cast<const uint8_t*>(meta.data()), meta.size());
    auto metaPacket = prot::serialize(prot::PacketHeader{prot::PacketType::Meta, 0, 0}, metaBytes);
    sendAndWaitForAck(socket, target, metaPacket, 0);


    std::array<uint8_t, prot::kMaxPayloadSize> buffer{};
    uint64_t totalSent = 0;

    uint32_t seq = 1; // 0 belongs to meta
    while (file) {
        file.read(reinterpret_cast<char*>(buffer.data()),
                  static_cast<std::streamsize>(buffer.size()));
        auto bytesRead = static_cast<std::size_t>(file.gcount());
        if (bytesRead == 0) {
            break;
        }

        auto dataPacket = prot::serialize(prot::PacketHeader{prot::PacketType::Data, 0, seq},
                                          std::span<const uint8_t>(buffer.data(), bytesRead));

        sendAndWaitForAck(socket, target, dataPacket, seq);
        seq++;

        totalSent += bytesRead;
    }

    auto finish = prot::serialize(prot::PacketHeader{prot::PacketType::Fin, 0, seq});
    sendAndWaitForAck(socket, target, finish, seq);

    std::cout << "[Bifrost] Sent '" << fileName << "' (" << totalSent << " bytes)\n";
}

void receiveFile(uint16_t port) {
    asio::io_context io;
    bifrost::net::UDPSocket socket(io, port);
    std::array<uint8_t, prot::kMaxPacketSize> buffer{};
    asio::ip::udp::endpoint sender;

    std::cout << "listening on port: " << port << std::endl;

    std::string meta;
    while (true) {
        std::size_t received = socket.receiveFrom(buffer, sender);
        auto packet = prot::deserialize(std::span<const uint8_t>(buffer.data(), received));
        if (!packet || packet->header.type != prot::PacketType::Meta) {
            continue;
        }

        meta.assign(reinterpret_cast<const char*>(packet->payload.data()), packet->payload.size());
        break;
    }

    auto separatorPos = meta.find('\n');
    if (separatorPos == std::string::npos) { // separator not found
        throw std::runtime_error("invalid metadata");
    }

    std::string rawName = meta.substr(0, separatorPos);

    uint64_t expectedSize = std::stoull(meta.substr(separatorPos + 1));

    std::string safeName = std::filesystem::path(rawName).filename().string();
    std::string outName = "received_" + safeName;

    std::ofstream out(outName, std::ios::binary);
    if (!out) {
        throw std::runtime_error("cannot create output file");
    }

    uint64_t totalReceived = 0;
    while (totalReceived < expectedSize) {
        std::size_t received = socket.receiveFrom(buffer, sender);
        auto packet = prot::deserialize(std::span<const uint8_t>(buffer.data(), received));

        if (!packet) {
            continue;
        }
        if (packet->header.type == prot::PacketType::Fin) {
            break;
        }
        if (packet->header.type == prot::PacketType::Data) {
            out.write(reinterpret_cast<const char*>(packet->payload.data()),
                      static_cast<std::streamsize>(packet->payload.size()));
            totalReceived += packet->payload.size();
        }
    }
    std::cout << "saved file: '" << outName << "' size: " << totalReceived << std::endl;
}

} // namespace bifrost::transfer
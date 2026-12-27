#include "transfer/transfer.hpp"
#include "net/udp_socket.hpp"
#include "protocol/packet.hpp"

#include <array>
#include <chrono>
#include <fstream>
#include <iostream>
#include <span>
#include <stdexcept>
#include <thread>

namespace bifrost::transfer {

namespace prot = bifrost::protocol;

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
    socket.sendTo(metaPacket, target);

    std::array<uint8_t, prot::kMaxPayloadSize> buffer{};
    uint64_t totalSent = 0;

    uint32_t seq = 0;
    while (file) {
        file.read(reinterpret_cast<char*>(buffer.data()),
                  static_cast<std::streamsize>(buffer.size()));
        auto bytesRead = static_cast<std::size_t>(file.gcount());
        if (bytesRead == 0) {
            break;
        }

        auto dataPacket = prot::serialize(prot::PacketHeader{prot::PacketType::Data, 0, seq},
                                          std::span<const uint8_t>(buffer.data(), bytesRead));

        socket.sendTo(dataPacket, target);
        seq++;

        totalSent += bytesRead;
        std::this_thread::sleep_for(std::chrono::microseconds(100));
    }

    auto finish = prot::serialize(prot::PacketHeader{prot::PacketType::Fin, 0, seq});
    socket.sendTo(finish, target);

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
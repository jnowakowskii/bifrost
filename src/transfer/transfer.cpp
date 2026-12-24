#include "transfer/transfer.hpp"
#include "net/udp_socket.hpp"

#include <array>
#include <chrono>
#include <fstream>
#include <iostream>
#include <span>
#include <stdexcept>
#include <thread>

namespace bifrost::transfer {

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
    socket.sendTo(metaBytes, target);

    std::array<uint8_t, kChunkSize> buffer{};
    uint64_t totalSent = 0;

    while (file) {
        file.read(reinterpret_cast<char*>(buffer.data()),
                  static_cast<std::streamsize>(buffer.size()));
        auto bytesRead = static_cast<std::size_t>(file.gcount());
        if (bytesRead == 0) {
            break;
        }

        socket.sendTo(std::span<const uint8_t>(buffer.data(), bytesRead), target);
        totalSent += bytesRead;
        std::this_thread::sleep_for(std::chrono::microseconds(100));
    }

    std::cout << "[Bifrost] Sent '" << fileName << "' (" << totalSent << " bytes)\n";
}

void receiveFile(uint16_t port) {
    asio::io_context io;
    bifrost::net::UDPSocket socket(io, port);
    std::array<uint8_t, kChunkSize> buffer{};
    asio::ip::udp::endpoint sender;

    std::cout << "listening on port: " << port << std::endl;

    std::size_t metaLength = socket.receiveFrom(buffer, sender);
    std::string meta(reinterpret_cast<const char*>(buffer.data()), metaLength);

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
        out.write(reinterpret_cast<const char*>(buffer.data()),
                  static_cast<std::streamsize>(received));

        totalReceived += received;
    }
    std::cout << "saved file: '" << outName << "' size: " << totalReceived << std::endl;
}

} // namespace bifrost::transfer
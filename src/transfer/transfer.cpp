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

} // namespace bifrost::transfer
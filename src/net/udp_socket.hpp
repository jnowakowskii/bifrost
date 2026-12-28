#pragma once

#include <asio.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>


namespace bifrost::net {

class UDPSocket {
  public:
    explicit UDPSocket(asio::io_context& io_context, uint16_t port = 0);
    std::size_t sendTo(std::span<const uint8_t> data, const asio::ip::udp::endpoint& target);
    std::size_t receiveFrom(std::span<uint8_t> buffer, asio::ip::udp::endpoint& sender);

    std::optional<size_t> receiveFromWithTimeout(std::span<uint8_t> buffer,
                                                 asio::ip::udp::endpoint& sender,
                                                 std::chrono::milliseconds timeout);


  private:
    asio::io_context& io_context_;
    asio::ip::udp::socket socket_;
};

} // namespace bifrost::net

#include "net/udp_socket.hpp"

namespace bifrost::net {

UDPSocket::UDPSocket(asio::io_context& io_context, uint16_t port)
    : socket_(io_context, asio::ip::udp::endpoint(asio::ip::udp::v4(), port)) {
}

std::size_t UDPSocket::sendTo(std::span<const uint8_t> data,
                              const asio::ip::udp::endpoint& target) {
    return socket_.send_to(asio::buffer(data.data(), data.size()), target);
}

std::size_t UDPSocket::receiveFrom(std::span<uint8_t> buffer, asio::ip::udp::endpoint& sender) {
    return socket_.receive_from(asio::buffer(buffer.data(), buffer.size()), sender);
}

} // namespace bifrost::net
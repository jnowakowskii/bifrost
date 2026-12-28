#include "net/udp_socket.hpp"
#include <asio/error.hpp>
#include <asio/steady_timer.hpp>

namespace bifrost::net {

UDPSocket::UDPSocket(asio::io_context& io_context, uint16_t port)
    : io_context_(io_context),
      socket_(io_context, asio::ip::udp::endpoint(asio::ip::udp::v4(), port)) {
}

std::size_t UDPSocket::sendTo(std::span<const uint8_t> data,
                              const asio::ip::udp::endpoint& target) {
    return socket_.send_to(asio::buffer(data.data(), data.size()), target);
}

std::size_t UDPSocket::receiveFrom(std::span<uint8_t> buffer, asio::ip::udp::endpoint& sender) {
    return socket_.receive_from(asio::buffer(buffer.data(), buffer.size()), sender);
}

std::optional<size_t> UDPSocket::receiveFromWithTimeout(std::span<uint8_t> buffer,
                                                        asio::ip::udp::endpoint& sender,
                                                        std::chrono::milliseconds timeout) {

    std::optional<std::size_t> result = std::nullopt;
    asio::error_code receiveError;

    asio::steady_timer timer(io_context_, timeout);

    socket_.async_receive_from(asio::buffer(buffer.data(), buffer.size()), sender,
                               [&](const asio::error_code& ec, std::size_t bytes) {
                                   if (!ec) {
                                       result = bytes;
                                   } else if (ec != asio::error::operation_aborted) {
                                       receiveError = ec;
                                   }
                                   timer.cancel();
                               });

    timer.async_wait([&](const asio::error_code& ec) {
        if (!ec) {
            socket_.cancel();
        }
    });

    io_context_.restart();
    io_context_.run();

    if (receiveError) {
        throw asio::system_error(receiveError);
    }

    return result;
}

} // namespace bifrost::net
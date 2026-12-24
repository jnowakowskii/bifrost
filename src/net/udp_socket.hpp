#pragma once

#include <asio.hpp>
#include <cstddef>
#include <cstdint>
#include <span>


namespace bifrost::net{

    class UDPSocket{
    public:    
        explicit UDPSocket(asio::io_context& io_context, uint16_t port = 0);
        std::size_t sendTo(std::span<const uint8_t> data, const asio::ip::udp::endpoint& target);
        std::size_t receiveFrom(std::span<uint8_t> buffer, asio::ip::udp::endpoint& sender);
    private:
        asio::ip::udp::socket socket_;
    };

}

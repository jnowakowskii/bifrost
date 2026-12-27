cmake_minimum_required(VERSION 3.20)
project(bifrost VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(CLI11 CONFIG REQUIRED)
find_package(asio CONFIG REQUIRED)

add_executable(bifrost src/main.cpp src/net/udp_socket.cpp src/transfer/transfer.cpp src/protocol/packet.cpp)

target_include_directories(bifrost PRIVATE src)

if(WIN32)
    target_compile_definitions(bifrost PRIVATE _WIN32_WINNT=0x0A00)
endif()

target_link_libraries(bifrost PRIVATE
    CLI11::CLI11
    asio::asio
)
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

namespace bifrost::transfer {

constexpr std::size_t kChunkSize = 1200;

void sendFile(const std::filesystem::path& filepath, const std::string& host, uint16_t port);
void receiveFile(uint16_t port);

} // namespace bifrost::transfer
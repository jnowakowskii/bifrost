#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace bifrost::transfer {

void sendFile(const std::filesystem::path& filepath, const std::string& host, uint16_t port);
void receiveFile(uint16_t port);

} // namespace bifrost::transfer
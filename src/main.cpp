#include <array>
#include <CLI/CLI.hpp>
#include <filesystem>
#include <iostream>
#include <string>

#include "transfer/transfer.hpp"

namespace fs = std::filesystem;

int main(int argc, char** argv) {
    // .exe mode
    if (argc == 1) {
        std::cout << "=== BIFROST ===\n";
        std::cout << "[1] Receive a file\n";
        std::cout << "[2] Send a file\n";
        std::cout << "Select an option: ";

        int choice = 0;
        std::cin >> choice;
        std::cin.ignore();

        if (choice == 1) {
            std::string code;
            std::cout << "Enter the 4-word code: ";
            std::getline(std::cin, code);
            std::cout << "[Bifrost] Searching for room: " << code << "\n";
        } else if (choice == 2) {
            std::string path;
            std::cout << "Drag and drop a file here and press Enter: ";
            std::getline(std::cin, path);
            std::cout << "[Bifrost] Selected file: " << path << "\n";
        }

        std::cout << "\nPress Enter to exit...";
        std::cin.get();
        return 0;
    }

    // cli mode
    CLI::App app{"Bifrost - fast P2P file transfer"};
    app.require_subcommand(1);

    auto* sendCMD = app.add_subcommand("send", "Send a file");
    std::string filepath;
    sendCMD->add_option("file", filepath, "Path to the file")->required();

    auto* receiveCMD = app.add_subcommand("receive", "Receive a file");
    std::string receiveCode;
    receiveCMD->add_option("code", receiveCode, "Optional 4-word transfer code");

    CLI11_PARSE(app, argc, argv);

    if (*sendCMD) {
        if (!fs::exists(filepath)) {
            std::cerr << "Error: File '" << filepath << "' does not exist.\n";
            return 1;
        }
        std::cout << "[Bifrost] Preparing to send: " << filepath << " (" << fs::file_size(filepath)
                  << " bytes)\n";

        try {
            bifrost::transfer::sendFile(filepath, "127.0.0.1", 9000);

        } catch (const std::exception& e) {
            std::cerr << e.what() << std::endl;
            return 1;
        }

    } else if (*receiveCMD) {
        if (receiveCode.empty()) {
            std::cout << "[Bifrost] Enter the 4-word code: ";
            std::getline(std::cin, receiveCode);
        }
        std::cout << "[Bifrost] Searching for room: " << receiveCode << "\n";

        try {
            bifrost::transfer::receiveFile(9000);
        } catch (const std::exception& e) {
            std::cerr << e.what() << std::endl;
            return 1;
        }
    }

    return 0;
}
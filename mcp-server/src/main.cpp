// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronic_mcp/server.hpp"

#include <iostream>
#include <string>

#if defined(_WIN32)
    #include <fcntl.h>
    #include <io.h>
#endif

namespace {

void configure_binary_stdio() {
#if defined(_WIN32)
    // Evita la traducción \n -> \r\n en el transporte stdio de JSON-RPC.
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
}

}  // namespace

int main() {
    configure_binary_stdio();

    freelectronic::mcp::Server server;
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.empty()) {
            continue;
        }
        try {
            const auto request = freelectronic::Json::parse(line);
            const auto response = server.handle(request);
            if (!response.is_null()) {
                std::cout << response.dump() << '\n';
                std::cout.flush();
            }
        } catch (const freelectronic::Json::exception& e) {
            const freelectronic::Json error = {
                {"jsonrpc", "2.0"}, {"id", nullptr},
                {"error", {{"code", -32700}, {"message", std::string("parse error: ") + e.what()}}}};
            std::cout << error.dump() << '\n';
            std::cout.flush();
        }
    }
    return 0;
}

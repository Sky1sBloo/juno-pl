#include <cstdio>
#include <iostream>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

import junopl.lsp.server;
import junopl.lsp.transport;

int main() {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif

    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    JunoPL::Lsp::Transport transport(std::cin, std::cout, std::cerr);
    JunoPL::Lsp::Server server(transport);
    return server.run();
}

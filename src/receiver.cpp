// receiver.cpp — listens, verifies each frame, writes accepted payload bytes.
#include "cli.hpp"
#include "common.hpp"
#include "schemes.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <fstream>
#include <iostream>

int main(int argc, char* argv[]) {
    Cli args(argc, argv);
    if (args.has("help") || !args.has("output")) {
        std::cerr << "Usage: " << argv[0] << " --output FILE [--port N]\n";
        return args.has("help") ? 0 : 1;
    }
    const std::string outputPath = args.get("output");
    const int port = static_cast<int>(args.getInt("port", DEFAULT_PORT));

    int listenSock = socket(AF_INET, SOCK_STREAM, 0);
    if (listenSock < 0) { std::cerr << "socket() failed\n"; return 1; }
    int opt = 1;
    setsockopt(listenSock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(static_cast<u16>(port));
    if (bind(listenSock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::cerr << "bind() failed on port " << port << '\n'; return 1;
    }
    if (listen(listenSock, 1) < 0) { std::cerr << "listen() failed\n"; return 1; }
    std::cout << "Receiver listening on port " << port << " ... waiting for sender\n";

    sockaddr_in peer{}; socklen_t peerLen = sizeof(peer);
    int sock = accept(listenSock, reinterpret_cast<sockaddr*>(&peer), &peerLen);
    if (sock < 0) { std::cerr << "accept() failed\n"; return 1; }
    std::cout << "Sender connected.\n";

    std::vector<u8> meta;
    if (!recvFrame(sock, meta) || meta.size() < 3 || meta[0] > 4) {
        std::cerr << "Failed to read session header\n"; close(sock); return 1;
    }
    Scheme scheme = static_cast<Scheme>(meta[0]);
    u16 expected  = static_cast<u16>((meta[1] << 8) | meta[2]);
    std::cout << "Scheme=" << schemeName(scheme) << " expecting " << expected << " frame(s)\n";

    std::vector<u8> reconstructed;
    int accepted = 0, rejected = 0, total = 0;
    std::vector<u8> frameBytes;
    while (recvFrame(sock, frameBytes)) {
        if (frameBytes.size() < HEADER_SIZE) {
            std::cerr << "  malformed frame (too short), dropping\n"; continue;
        }
        ++total;
        Header h = Header::deserialize(
            std::vector<u8>(frameBytes.begin(), frameBytes.begin() + HEADER_SIZE));
        std::vector<u8> codeword(frameBytes.begin() + HEADER_SIZE, frameBytes.end());

        bool ok = verifyCodeword(codeword, scheme);
        std::cout << "  frame " << h.seq_no << ": data=" << h.data_length << "B -> "
                  << (ok ? "ACCEPTED" : "REJECTED (error detected)") << '\n';

        if (ok) {
            ++accepted;
            std::size_t ts = tailSize(scheme);
            if (codeword.size() < ts) { // guard against size_t underflow
                std::cerr << "  malformed frame (shorter than tail), dropping\n";
                --accepted; ++rejected; continue;
            }
            std::size_t dataLen = std::min<std::size_t>(h.data_length, codeword.size() - ts);
            reconstructed.insert(reconstructed.end(), codeword.begin(),
                                 codeword.begin() + static_cast<long>(dataLen));
        } else {
            ++rejected;
        }
    }
    close(sock); close(listenSock);

    std::ofstream outf(outputPath, std::ios::binary);
    outf.write(reinterpret_cast<const char*>(reconstructed.data()),
               static_cast<std::streamsize>(reconstructed.size()));

    std::cout << "\n---- Summary ----\n"
              << "Frames received: " << total   << '\n'
              << "Accepted:        " << accepted << '\n'
              << "Rejected:        " << rejected << '\n'
              << "Output written:  " << outputPath << " (" << reconstructed.size() << " bytes)\n";
    return 0;
}

// receiver.cpp
// Usage:
//   ./receiver <output_file> [port]
//
#include "common.hpp"
#include "schemes.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <fstream>
#include <iostream>
#include <vector>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <output_file> [port]\n";
        return 1;
    }
    const std::string outputPath = argv[1];
    const int port = (argc > 2) ? std::stoi(argv[2]) : DEFAULT_PORT;

    int listenSock = socket(AF_INET, SOCK_STREAM, 0);
    if (listenSock < 0) {
        std::cerr << "socket() failed\n";
        return 1;
    }
    int opt = 1;
    setsockopt(listenSock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(static_cast<u16>(port));
    if (bind(listenSock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::cerr << "bind() failed on port " << port << '\n';
        return 1;
    }
    if (listen(listenSock, 1) < 0) {
        std::cerr << "listen() failed\n";
        return 1;
    }
    std::cout << "Receiver listening on port " << port << " ... waiting for sender\n";

    sockaddr_in peer{};
    socklen_t peerLen = sizeof(peer);
    int sock = accept(listenSock, reinterpret_cast<sockaddr*>(&peer), &peerLen);
    if (sock < 0) {
        std::cerr << "accept() failed\n";
        return 1;
    }
    std::cout << "Sender connected.\n";

    // From session header(meta), unpack the scheme and frame count
    std::vector<u8> meta;
    if (!recvFrame(sock, meta) || meta.size() < 3) {
        std::cerr << "Failed to read session header\n";
        close(sock);
        return 1;
    }
    Scheme scheme = static_cast<Scheme>(meta[0]);
    u16 expectedFrames = (static_cast<u16>(meta[1]) << 8) | meta[2];
    std::cout << "Scheme=" << schemeName(scheme) << " expecting " << expectedFrames << " frame(s)\n";

    std::vector<u8> reconstructed;
    int accepted = 0, rejected = 0, total = 0;

    std::vector<u8> frameBytes;
    while (recvFrame(sock, frameBytes)) {
        if (frameBytes.size() < HEADER_SIZE) {
            std::cerr << "  malformed frame (too short), dropping\n";
            continue;
        }
        ++total;
        std::vector<u8> headerBytes(frameBytes.begin(), frameBytes.begin() + HEADER_SIZE);
        std::vector<u8> codeword(frameBytes.begin() + HEADER_SIZE, frameBytes.end());
        Header h = Header::deserialize(headerBytes);

        bool ok = verifyCodeword(codeword, scheme);
        std::cout << "  frame " << h.seq_no << ": data=" << h.data_length << "B -> "
                  << (ok ? "ACCEPTED" : "REJECTED (error detected)") << '\n';

        if (ok) {
            ++accepted;
            std::size_t ts = tailSize(scheme);
            std::size_t dataLen = std::min<std::size_t>(h.data_length, codeword.size() - ts);
            reconstructed.insert(reconstructed.end(), codeword.begin(),
                                  codeword.begin() + static_cast<long>(dataLen));
        } else {
            ++rejected;
        }
    }
    close(sock);
    close(listenSock);

    std::ofstream outf(outputPath, std::ios::binary);
    outf.write(reinterpret_cast<const char*>(reconstructed.data()),
               static_cast<std::streamsize>(reconstructed.size()));
    outf.close();

    std::cout << "\n---- Summary ----\n"
              << "Frames received: " << total << '\n'
              << "Accepted:        " << accepted << '\n'
              << "Rejected:        " << rejected << '\n'
              << "Output written:  " << outputPath << " (" << reconstructed.size() << " bytes)\n"
              << "Note: rejected frames are dropped, so the output file will differ from\n"
              << "the original input whenever any frame was corrupted and rejected.\n";
    return 0;
}

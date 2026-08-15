// sender.cpp

// Reads the file, splits it into Ethernet-style frames (16B header +
// 46..1500B payload),
#include "common.hpp"
#include "errors.hpp"
#include "schemes.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <fstream>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

namespace {
const std::vector<u8> kSenderMac = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x01};
const std::vector<u8> kReceiverMac = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x02};
} // namespace

int main(int argc, char* argv[]) {
    if (argc < 4) {
        std::cerr << "Usage: " << argv[0]
                  << " <input_file> <scheme> <error_type> [error_param] [error_prob] [ip] [port]\n"
                  << "  scheme:     checksum | crc8 | crc10 | crc16 | crc32\n"
                  << "  error_type: none | single | two | odd | burst\n"
                  << "  error_prob: probability a given frame is corrupted, default 0.5\n";
        return 1;
    }

    const std::string inputPath = argv[1];
    Scheme scheme;
    ErrorType errType;
    try {
        scheme = parseScheme(argv[2]);
        errType = parseErrorType(argv[3]);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    int errorParam = (argc > 4) ? std::stoi(argv[4]) : (errType == ErrorType::ODD ? 3 : 5);
    double errorProb = (argc > 5) ? std::stod(argv[5]) : 0.5;
    const std::string ip = (argc > 6) ? argv[6] : DEFAULT_IP;
    const int port = (argc > 7) ? std::stoi(argv[7]) : DEFAULT_PORT;

    // Read input:
    std::ifstream inf(inputPath, std::ios::binary);
    if (!inf) {
        std::cerr << "Can't open input file: " << inputPath << '\n';
        return 1;
    }
    std::vector<u8> buf((std::istreambuf_iterator<char>(inf)), std::istreambuf_iterator<char>());
    std::cout << "Read " << buf.size() << " bytes from " << inputPath << '\n';

    // Chunk into payload
    std::vector<std::vector<u8>> chunks;
    if (buf.empty()) {
        chunks.emplace_back(); // still send one (empty) frame
    }
    for (std::size_t i = 0; i < buf.size(); i += DEFAULT_PAYLOAD_CAP) {
        std::size_t end = std::min(i + DEFAULT_PAYLOAD_CAP, buf.size());
        chunks.emplace_back(buf.begin() + static_cast<long>(i),
                            buf.begin() + static_cast<long>(end));
    }
    std::cout << "Split into " << chunks.size() << " frame(s). Scheme=" << schemeName(scheme)
              << " error=" << errorTypeName(errType)
              << (errType != ErrorType::NONE ? " (p=" + std::to_string(errorProb) + ")" : "")
              << '\n';

    // ---- Connect to receiver ----
    // address_fmily_internet, socket_stream(stp)
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        std::cerr << "socket() failed\n";
        return 1;
    }
    // socket_address_internet
    sockaddr_in serv{};
    // socket_internet_family
    serv.sin_family = AF_INET;
    // socket_internet_port
    serv.sin_port = htons(static_cast<u16>(port));
    // internet_presentation_to_network
    if (inet_pton(AF_INET, ip.c_str(), &serv.sin_addr) != 1) {
        std::cerr << "Invalid IP address: " << ip << '\n';
        return 1;
    }
    if (connect(sock, reinterpret_cast<sockaddr*>(&serv), sizeof(serv)) < 0) {
        std::cerr << "Can't connect to receiver at " << ip << ':' << port
                  << " (is receiver running?)\n";
        close(sock);
        return 1;
    }

    // First frame of the "session" tells the receiver which scheme is in
    // use and how many frames to expect, so it doesn't need it passed on
    // its own command line.
    {
        std::vector<u8> meta;
        meta.push_back(static_cast<u8>(scheme));
        u16 nFrames = static_cast<u16>(chunks.size());
        meta.push_back(static_cast<u8>(nFrames >> 8));
        meta.push_back(static_cast<u8>(nFrames & 0xFF));
        if (!sendFrame(sock, meta)) {
            std::cerr << "Failed to send session header\n";
            close(sock);
            return 1;
        }
    }

    int errorsInjected = 0;
    for (std::size_t idx = 0; idx < chunks.size(); ++idx) {
        Header h;
        h.sender_mac = kSenderMac;
        h.receiver_mac = kReceiverMac;
        h.seq_no = static_cast<u16>(idx);
        h.data_length = static_cast<u16>(chunks[idx].size());

        std::vector<u8> paddedPayload = padPayload(chunks[idx]);
        std::vector<u8> tail = computeTail(paddedPayload, scheme);

        std::vector<u8> codeword = paddedPayload;
        codeword.insert(codeword.end(), tail.begin(), tail.end());

        // randomly inject error
        bool willCorrupt = (errType != ErrorType::NONE) && shouldInjectError(errorProb);
        if (willCorrupt) {
            injectError(codeword, errType, errorParam);
            ++errorsInjected;
        }

        std::vector<u8> frameBytes = h.serialize();
        frameBytes.insert(frameBytes.end(), codeword.begin(), codeword.end());

        if (!sendFrame(sock, frameBytes)) {
            std::cerr << "Send failed on frame " << idx << '\n';
            break;
        }
        std::cout << "  frame " << idx << ": data=" << h.data_length << "B"
                  << " tail=" << tail.size() << "B" << (willCorrupt ? "  [error injected]" : "")
                  << '\n';
    }

    close(sock);
    std::cout << "Done. Sent " << chunks.size() << " frame(s), corrupted " << errorsInjected
              << ".\n";
    return 0;
}

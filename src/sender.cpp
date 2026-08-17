// sender.cpp — reads a file, splits it into Ethernet-style frames
// (16B header + 46..1500B codeword), optionally corrupts them, sends them.
#include "cli.hpp"
#include "common.hpp"
#include "errors.hpp"
#include "schemes.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <fstream>
#include <iostream>
#include <netinet/in.h>
#include <random>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

namespace {
const std::vector<u8> kSenderMac = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x01};
const std::vector<u8> kReceiverMac = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x02};

void usage(const char* prog) {
    std::cerr
        << "Usage: " << prog
        << " --input FILE --scheme S --error E [options]\n"
           "  --input   FILE   file to transmit (required)\n"
           "  --scheme  S      checksum | crc8 | crc10 | crc16 | crc32 (required)\n"
           "  --error   E      none | single | two | odd | burst (required)\n"
           "  --param   N      odd count / burst length        (default: 3 for odd, 5 for burst)\n"
           "  --prob    P      probability a frame is corrupted (default: 0.5)\n"
           "  --ip      IP     receiver address                 (default: "
        << DEFAULT_IP
        << ")\n"
           "  --port    N      receiver port                    (default: "
        << DEFAULT_PORT
        << ")\n"
           "  --seed    N      RNG seed for reproducible runs   (default: random)\n";
}
} // namespace

int main(int argc, char* argv[]) {
    Cli args(argc, argv);
    if (args.has("help") || !args.has("input") || !args.has("scheme") || !args.has("error")) {
        usage(argv[0]);
        return args.has("help") ? 0 : 1;
    }

    Scheme scheme;
    ErrorType errType;
    try {
        scheme = parseScheme(args.get("scheme"));
        errType = parseErrorType(args.get("error"));
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }

    int param = static_cast<int>(args.getInt("param", errType == ErrorType::ODD ? 3 : 5));
    double prob = args.getDouble("prob", 0.5);
    auto ip = args.get("ip", DEFAULT_IP);
    int port = static_cast<int>(args.getInt("port", DEFAULT_PORT));

    std::mt19937 rng;
    if (args.has("seed"))
        rng.seed(static_cast<std::uint32_t>(args.getInt("seed", 0)));
    else
        rng.seed(std::random_device{}());

    std::ifstream inf(args.get("input"), std::ios::binary);
    if (!inf) {
        std::cerr << "Can't open input file: " << args.get("input") << '\n';
        return 1;
    }
    std::vector<u8> buf((std::istreambuf_iterator<char>(inf)), std::istreambuf_iterator<char>());
    std::cout << "Read " << buf.size() << " bytes from " << args.get("input") << '\n';

    std::vector<std::vector<u8>> chunks;
    if (buf.empty())
        chunks.emplace_back(); // still send one (empty) frame
    for (std::size_t i = 0; i < buf.size(); i += DEFAULT_PAYLOAD_SIZE) {
        std::size_t end = std::min(i + DEFAULT_PAYLOAD_SIZE, buf.size());
        chunks.emplace_back(buf.begin() + static_cast<long>(i),
                            buf.begin() + static_cast<long>(end));
    }
    std::cout << "Split into " << chunks.size() << " frame(s). scheme=" << schemeName(scheme)
              << " error=" << errorTypeName(errType)
              << (errType != ErrorType::NONE ? " (p=" + std::to_string(prob) + ")" : "") << '\n';

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        std::cerr << "socket() failed\n";
        return 1;
    }
    sockaddr_in serv{};
    serv.sin_family = AF_INET;
    serv.sin_port = htons(static_cast<u16>(port));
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

    // Session header: scheme + frame count, so the receiver needs no extra CLI args.
    {
        std::vector<u8> meta;
        meta.push_back(static_cast<u8>(scheme));
        u16 n = static_cast<u16>(chunks.size());
        meta.push_back(static_cast<u8>(n >> 8));
        meta.push_back(static_cast<u8>(n & 0xFF));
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

        std::vector<u8> codeword = padPayload(chunks[idx]);
        std::vector<u8> tail = computeTail(codeword, scheme);
        codeword.insert(codeword.end(), tail.begin(), tail.end());

        bool willCorrupt = (errType != ErrorType::NONE) && shouldInjectError(prob, rng);
        if (willCorrupt) {
            injectError(codeword, errType, param, rng);
            ++errorsInjected;
        }

        std::vector<u8> frameBytes = h.serialize();
        frameBytes.insert(frameBytes.end(), codeword.begin(), codeword.end());
        if (!sendFrame(sock, frameBytes)) {
            std::cerr << "Send failed on frame " << idx << '\n';
            break;
        }

        std::cout << "  frame " << idx << ": data=" << h.data_length << "B tail=" << tail.size()
                  << "B" << (willCorrupt ? "  [error injected]" : "") << '\n';
    }

    close(sock);
    std::cout << "Done. Sent " << chunks.size() << " frame(s), corrupted " << errorsInjected
              << ".\n";
    return 0;
}

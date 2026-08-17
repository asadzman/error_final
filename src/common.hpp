#pragma once
#include <cstdint>
#include <string>
#include <vector>

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;

constexpr const char* DEFAULT_IP = "127.0.0.1";
constexpr int DEFAULT_PORT = 9000;

// Ethernet IEEE 802.3: codeword (payload+tail) must stay in [46, 1500] bytes.
constexpr std::size_t MIN_PAYLOAD = 46;
constexpr std::size_t MAX_CODEWORD = 1500;
constexpr std::size_t MAX_TAIL = 4;               // CRC-32 is the largest tail
constexpr std::size_t DEFAULT_PAYLOAD_SIZE = 100; //
constexpr std::size_t HEADER_SIZE = 16;           // 6+6 MAC + 2 seq + 2 len

enum class Scheme : u8 { CHECKSUM = 0, CRC8, CRC10, CRC16, CRC32 };
enum class ErrorType : u8 { NONE = 0, SINGLE_BIT, TWO_ISOLATED, ODD, BURST };

Scheme parseScheme(const std::string& s);
ErrorType parseErrorType(const std::string& s);
const char* schemeName(Scheme s);
const char* errorTypeName(ErrorType e);
std::size_t tailSize(Scheme s);

// Zero-pad to the 46-byte Ethernet minimum payload.
std::vector<u8> padPayload(const std::vector<u8>& data);

struct Header {
    std::vector<u8> sender_mac;
    std::vector<u8> receiver_mac;
    u16 seq_no = 0;
    u16 data_length = 0;
    std::vector<u8> serialize() const; // exactly 16 bytes
    static Header deserialize(const std::vector<u8>& b);
};

// Length-prefixed (u16 BE) message framing over the TCP byte stream.
bool sendFrame(int sock, const std::vector<u8>& bytes);
bool recvFrame(int sock, std::vector<u8>& bytes);

#pragma once
#include <cstdint>
#include <string>
#include <vector>

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;

constexpr std::size_t MAC_ADDRESS_SIZE = 6;
constexpr std::size_t HEADER_SIZE = 2 * MAC_ADDRESS_SIZE + 2 + 2;
constexpr std::size_t MIN_PAYLOAD_SIZE = 46;
constexpr std::size_t MAX_PAYLOAD_SIZE = 1500;
constexpr std::size_t DEFAULT_PAYLOAD_CAP =
    100; // bytes of real data per frame, must be in [46,1500]

constexpr int DEFAULT_PORT = 5050;
constexpr const char* DEFAULT_IP = "127.0.0.1";

// Error Detection scheme , and helpers
enum class Scheme { CHECKSUM, CRC8, CRC10, CRC16, CRC32 };

Scheme parseScheme(const std::string& s);
std::string schemeName(Scheme s);
std::size_t tailSize(Scheme s); // bytes appended to payload
u32 schemePolynomial(Scheme s);
int schemeWidth(Scheme s); // bits (only meaningful for CRC)

// Error type
enum class ErrorType { NONE, SINGLE_BIT, TWO_ISOLATED, ODD, BURST };

ErrorType parseErrorType(const std::string& s);
std::string errorTypeName(ErrorType e);

// Frame header
struct Header {
    std::vector<u8> sender_mac;   // 6 bytes
    std::vector<u8> receiver_mac; // 6 bytes
    u16 seq_no = 0;
    u16 data_length = 0; // actual (unpadded) payload length in this frame

    std::vector<u8> serialize() const;
    static Header deserialize(const std::vector<u8>& buf); // expects HEADER_SIZE bytes
};

//to pad data to correct lenght
std::vector<u8> padPayload(std::vector<u8> data);

//socket helpers
bool sendAll(int sock, const u8* data, std::size_t len);
bool recvAll(int sock, u8* data, std::size_t len);

// sends a 4-byte big-endian length prefix followed by frameBytes
bool sendFrame(int sock, const std::vector<u8>& frameBytes);

// reads the length prefix + frame. Returns false on clean connection close.
bool recvFrame(int sock, std::vector<u8>& frameBytes);

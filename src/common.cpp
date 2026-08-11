#include "common.hpp"
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdexcept>
#include <cstring>

// scheme helpers
Scheme parseScheme(const std::string& s) {
    if (s == "checksum") return Scheme::CHECKSUM;
    if (s == "crc8")     return Scheme::CRC8;
    if (s == "crc10")    return Scheme::CRC10;
    if (s == "crc16")    return Scheme::CRC16;
    if (s == "crc32")    return Scheme::CRC32;
    throw std::invalid_argument("Unknown scheme '" + s +
        "'. Use one of: checksum, crc8, crc10, crc16, crc32");
}

std::string schemeName(Scheme s) {
    switch (s) {
        case Scheme::CHECKSUM: return "checksum";
        case Scheme::CRC8:     return "crc8";
        case Scheme::CRC10:    return "crc10";
        case Scheme::CRC16:    return "crc16";
        case Scheme::CRC32:    return "crc32";
    }
    return "unknown";
}

std::size_t tailSize(Scheme s) {
    switch (s) {
        case Scheme::CHECKSUM: return 2;
        case Scheme::CRC8:     return 1;
        case Scheme::CRC10:    return 2; // 10 bits stored in 2 bytes (6 bits unused, top-justified)
        case Scheme::CRC16:    return 2;
        case Scheme::CRC32:    return 4;
    }
    return 0;
}

// Generator polynomials, low-order bits only (implicit leading 1 bit is
// represented by the register width, per the standard bit-serial CRC algorithm).
// x^8+x^7+x^6+x^4+x^2+1 : 0xD5 (CRC-8, width 8)
// x^10+x^9+x^5+x^4+x+1 : 0x233 (CRC-10, width 10)
// x^16+x^15+x^2+1 : 0x8005 (CRC-16, width 16)
// x^32+x^26+...+1 : 0x04C11DB7 (CRC-32, width 32)
u32 schemePolynomial(Scheme s) {
    switch (s) {
        case Scheme::CRC8:  return 0xD5u;
        case Scheme::CRC10: return 0x233u;
        case Scheme::CRC16: return 0x8005u;
        case Scheme::CRC32: return 0x04C11DB7u;
        default: return 0;
    }
}

int schemeWidth(Scheme s) {
    switch (s) {
        case Scheme::CRC8:  return 8;
        case Scheme::CRC10: return 10;
        case Scheme::CRC16: return 16;
        case Scheme::CRC32: return 32;
        default: return 0;
    }
}

// ErrorType

ErrorType parseErrorType(const std::string& s) {
    if (s == "none")   return ErrorType::NONE;
    if (s == "single") return ErrorType::SINGLE_BIT;
    if (s == "two")    return ErrorType::TWO_ISOLATED;
    if (s == "odd")    return ErrorType::ODD;
    if (s == "burst")  return ErrorType::BURST;
    throw std::invalid_argument("Unknown error type '" + s +
        "'. Use one of: none, single, two, odd, burst");
}

std::string errorTypeName(ErrorType e) {
    switch (e) {
        case ErrorType::NONE:        return "none";
        case ErrorType::SINGLE_BIT:  return "single";
        case ErrorType::TWO_ISOLATED:return "two";
        case ErrorType::ODD:         return "odd";
        case ErrorType::BURST:       return "burst";
    }
    return "unknown";
}

// Header serialize and deserialize

std::vector<u8> Header::serialize() const {
    std::vector<u8> out;
    out.reserve(HEADER_SIZE);
    out.insert(out.end(), sender_mac.begin(), sender_mac.end());
    out.insert(out.end(), receiver_mac.begin(), receiver_mac.end());
    out.push_back(static_cast<u8>(seq_no >> 8));
    out.push_back(static_cast<u8>(seq_no & 0xFF));
    out.push_back(static_cast<u8>(data_length >> 8));
    out.push_back(static_cast<u8>(data_length & 0xFF));
    return out;
}

Header Header::deserialize(const std::vector<u8>& buf) {
    if (buf.size() < HEADER_SIZE)
        throw std::runtime_error("Header::deserialize: buffer too small");
    Header h;
    h.sender_mac.assign(buf.begin(), buf.begin() + MAC_ADDRESS_SIZE);
    h.receiver_mac.assign(buf.begin() + MAC_ADDRESS_SIZE, buf.begin() + 2 * MAC_ADDRESS_SIZE);
    std::size_t off = 2 * MAC_ADDRESS_SIZE;
    h.seq_no = (static_cast<u16>(buf[off]) << 8) | buf[off + 1];
    h.data_length = (static_cast<u16>(buf[off + 2]) << 8) | buf[off + 3];
    return h;
}

std::vector<u8> padPayload(std::vector<u8> data) {
    while (data.size() < MIN_PAYLOAD_SIZE) data.push_back(0);
    if (data.size() % 2 != 0) data.push_back(0); // keep it even for 16-bit checksum words
    return data;
}

// Socket helpers

bool sendAll(int sock, const u8* data, std::size_t len) {
    std::size_t sent = 0;
    while (sent < len) {
        ssize_t n = send(sock, data + sent, len - sent, 0);
        if (n <= 0) return false;
        sent += static_cast<std::size_t>(n);
    }
    return true;
}

bool recvAll(int sock, u8* data, std::size_t len) {
    std::size_t got = 0;
    while (got < len) {
        ssize_t n = recv(sock, data + got, len - got, 0);
        if (n == 0) return false;   // peer closed
        if (n < 0)  return false;   // error
        got += static_cast<std::size_t>(n);
    }
    return true;
}

bool sendFrame(int sock, const std::vector<u8>& frameBytes) {
    u32 len = htonl(static_cast<u32>(frameBytes.size()));
    if (!sendAll(sock, reinterpret_cast<const u8*>(&len), sizeof(len))) return false;
    return sendAll(sock, frameBytes.data(), frameBytes.size());
}

bool recvFrame(int sock, std::vector<u8>& frameBytes) {
    u32 lenNet = 0;
    if (!recvAll(sock, reinterpret_cast<u8*>(&lenNet), sizeof(lenNet))) return false;
    u32 len = ntohl(lenNet);
    frameBytes.assign(len, 0);
    if (len == 0) return true;
    return recvAll(sock, frameBytes.data(), frameBytes.size());
}

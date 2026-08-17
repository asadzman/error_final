#include "common.hpp"
#include <sys/socket.h>
#include <unistd.h>
#include <stdexcept>

Scheme parseScheme(const std::string& s) {
    if (s == "checksum") return Scheme::CHECKSUM;
    if (s == "crc8")     return Scheme::CRC8;
    if (s == "crc10")    return Scheme::CRC10;
    if (s == "crc16")    return Scheme::CRC16;
    if (s == "crc32")    return Scheme::CRC32;
    throw std::invalid_argument("unknown scheme: " + s);
}
ErrorType parseErrorType(const std::string& s) {
    if (s == "none")   return ErrorType::NONE;
    if (s == "single") return ErrorType::SINGLE_BIT;
    if (s == "two")    return ErrorType::TWO_ISOLATED;
    if (s == "odd")    return ErrorType::ODD;
    if (s == "burst")  return ErrorType::BURST;
    throw std::invalid_argument("unknown error type: " + s);
}
const char* schemeName(Scheme s) {
    switch (s) {
        case Scheme::CHECKSUM: return "checksum";
        case Scheme::CRC8:     return "crc8";
        case Scheme::CRC10:    return "crc10";
        case Scheme::CRC16:    return "crc16";
        case Scheme::CRC32:    return "crc32";
    }
    return "?";
}
const char* errorTypeName(ErrorType e) {
    switch (e) {
        case ErrorType::NONE:         return "none";
        case ErrorType::SINGLE_BIT:   return "single";
        case ErrorType::TWO_ISOLATED: return "two";
        case ErrorType::ODD:          return "odd";
        case ErrorType::BURST:        return "burst";
    }
    return "?";
}
std::size_t tailSize(Scheme s) {
    switch (s) {
        case Scheme::CHECKSUM: return 2;
        case Scheme::CRC8:     return 1;
        case Scheme::CRC10:    return 2;
        case Scheme::CRC16:    return 2;
        case Scheme::CRC32:    return 4;
    }
    return 0;
}

std::vector<u8> padPayload(const std::vector<u8>& data) {
    std::vector<u8> p = data;
    if (p.size() < MIN_PAYLOAD) p.resize(MIN_PAYLOAD, 0);
    return p;
}

std::vector<u8> Header::serialize() const {
    std::vector<u8> v;
    v.reserve(HEADER_SIZE);
    for (std::size_t i = 0; i < 6; ++i) v.push_back(i < sender_mac.size()   ? sender_mac[i]   : 0);
    for (std::size_t i = 0; i < 6; ++i) v.push_back(i < receiver_mac.size() ? receiver_mac[i] : 0);
    v.push_back(static_cast<u8>(seq_no >> 8));      v.push_back(static_cast<u8>(seq_no & 0xFF));
    v.push_back(static_cast<u8>(data_length >> 8)); v.push_back(static_cast<u8>(data_length & 0xFF));
    return v;
}
Header Header::deserialize(const std::vector<u8>& b) {
    if (b.size() < HEADER_SIZE) throw std::invalid_argument("header too short");
    Header h;
    h.sender_mac.assign(b.begin(),     b.begin() + 6);
    h.receiver_mac.assign(b.begin()+6, b.begin() + 12);
    h.seq_no      = static_cast<u16>((b[12] << 8) | b[13]);
    h.data_length = static_cast<u16>((b[14] << 8) | b[15]);
    return h;
}

static bool sendAll(int sock, const u8* p, std::size_t n) {
    while (n > 0) {
        ssize_t k = ::send(sock, p, n, MSG_NOSIGNAL);
        if (k <= 0) return false;
        p += k; n -= static_cast<std::size_t>(k);
    }
    return true;
}
static bool readExact(int sock, u8* p, std::size_t n) {
    while (n > 0) {
        ssize_t k = ::recv(sock, p, n, 0);
        if (k <= 0) return false;
        p += k; n -= static_cast<std::size_t>(k);
    }
    return true;
}
bool sendFrame(int sock, const std::vector<u8>& b) {
    if (b.size() > 0xFFFF) return false;
    u8 hdr[2] = { static_cast<u8>(b.size() >> 8), static_cast<u8>(b.size() & 0xFF) };
    return sendAll(sock, hdr, 2) && (b.empty() || sendAll(sock, b.data(), b.size()));
}
bool recvFrame(int sock, std::vector<u8>& b) {
    u8 hdr[2];
    if (!readExact(sock, hdr, 2)) return false;
    std::size_t len = (static_cast<std::size_t>(hdr[0]) << 8) | hdr[1];
    b.resize(len);
    return len == 0 || readExact(sock, b.data(), len);
}

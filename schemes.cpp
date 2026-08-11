#include "schemes.hpp"

u16 computeChecksum(const std::vector<u8>& data) {
    u32 sum = 0;
    for (std::size_t i = 0; i < data.size(); i += 2) {
        u16 word = static_cast<u16>(data[i]) << 8;
        if (i + 1 < data.size()) word |= data[i + 1];
        sum += word;
        while (sum >> 16) sum = (sum & 0xFFFFu) + (sum >> 16); // end-around carry
    }
    return static_cast<u16>(~sum & 0xFFFFu);
}

// ---------------- Generic bit-serial CRC ----------------

static inline u32 crcMask(int width) {
    return (width >= 32) ? 0xFFFFFFFFu : ((1u << width) - 1u);
}

static inline void pushBit(u32& reg, u32 poly, int width, int bit) {
    const u32 mask   = crcMask(width);
    const u32 topbit = 1u << (width - 1);
    u32 msb = (reg & topbit) ? 1u : 0u;
    reg = ((reg << 1) | static_cast<u32>(bit)) & mask;
    if (msb) reg ^= (poly & mask);
}

static inline void pushByte(u32& reg, u32 poly, int width, u8 byte) {
    for (int i = 7; i >= 0; --i) pushBit(reg, poly, width, (byte >> i) & 1);
}

u32 computeCRCEncode(const std::vector<u8>& payload, u32 poly, int width) {
    u32 reg = 0;
    for (u8 b : payload) pushByte(reg, poly, width, b);
    for (int i = 0; i < width; ++i) pushBit(reg, poly, width, 0);
    return reg & crcMask(width);
}

u32 computeCRCCheck(const std::vector<u8>& payload, u32 remainder, u32 poly, int width) {
    u32 reg = 0;
    for (u8 b : payload) pushByte(reg, poly, width, b);
    for (int i = width - 1; i >= 0; --i) pushBit(reg, poly, width, (remainder >> i) & 1);
    return reg & crcMask(width);
}

std::vector<u8> crcToBytes(u32 crc, int width, std::size_t numBytes) {
    u32 shifted = crc << (numBytes * 8 - static_cast<std::size_t>(width));
    std::vector<u8> out(numBytes, 0);
    for (std::size_t i = 0; i < numBytes; ++i)
        out[i] = static_cast<u8>((shifted >> ((numBytes - 1 - i) * 8)) & 0xFF);
    return out;
}

u32 bytesToCrc(const std::vector<u8>& bytes, int width) {
    u32 v = 0;
    for (u8 b : bytes) v = (v << 8) | b;
    v >>= (bytes.size() * 8 - static_cast<std::size_t>(width));
    return v;
}

// compute tail for codeword + scheme
std::vector<u8> computeTail(const std::vector<u8>& payload, Scheme scheme) {
    if (scheme == Scheme::CHECKSUM) {
        u16 c = computeChecksum(payload);
        return { static_cast<u8>(c >> 8), static_cast<u8>(c & 0xFF) };
    }
    u32 poly  = schemePolynomial(scheme);
    int width = schemeWidth(scheme);
    u32 crc   = computeCRCEncode(payload, poly, width);
    return crcToBytes(crc, width, tailSize(scheme));
}

bool verifyCodeword(const std::vector<u8>& codeword, Scheme scheme) {
    if (scheme == Scheme::CHECKSUM) {
        return computeChecksum(codeword) == 0;
    }
    std::size_t ts = tailSize(scheme);
    if (codeword.size() < ts) return false;

    std::vector<u8> payload(codeword.begin(), codeword.end() - static_cast<long>(ts));
    std::vector<u8> tailBytes(codeword.end() - static_cast<long>(ts), codeword.end());

    int width = schemeWidth(scheme);
    u32 poly  = schemePolynomial(scheme);
    u32 R     = bytesToCrc(tailBytes, width);
    return computeCRCCheck(payload, R, poly, width) == 0;
}

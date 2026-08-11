#include "schemes.hpp"

// Checksum
u16 computeChecksum(const std::vector<u8>& data) {
    u32 sum = 0;
    for (std::size_t i = 0; i < data.size(); i += 2) {
        u16 word = static_cast<u16>(data[i]) << 8;
        if (i + 1 < data.size())
            word |= data[i + 1];
        sum += word;
        while (sum >> 16)
            sum = (sum & 0xFFFFu) + (sum >> 16); // end-around carry
    }
    return static_cast<u16>(~sum & 0xFFFFu);
}

static constexpr u8 CRC8_POLY = 0xD5;
u8 computeCRC8(const std::vector<u8>& data) {
    u8 crc = 0x00;
    for (u8 byte : data) {
        crc ^= byte;
        for (int i = 0; i < 8; ++i) {
            if (crc & 0x80)
                crc = static_cast<u8>((crc << 1) ^ CRC8_POLY);
            else
                crc = static_cast<u8>(crc << 1);
        }
    }
    return crc;
}

static constexpr u16 CRC16_POLY = 0x8005;
u16 computeCRC16(const std::vector<u8>& data) {
    u16 crc = 0x0000;
    for (u8 byte : data) {
        crc ^= static_cast<u16>(byte) << 8;
        for (int i = 0; i < 8; ++i) {
            if (crc & 0x8000)
                crc = static_cast<u16>((crc << 1) ^ CRC16_POLY);
            else
                crc = static_cast<u16>(crc << 1);
        }
    }
    return crc;
}

static constexpr u32 CRC32_POLY = 0x04C11DB7;
u32 computeCRC32(const std::vector<u8>& data) {
    u32 crc = 0x00000000;
    for (u8 byte : data) {
        crc ^= static_cast<u32>(byte) << 24;
        for (int i = 0; i < 8; ++i) {
            if (crc & 0x80000000u)
                crc = (crc << 1) ^ CRC32_POLY;
            else
                crc = (crc << 1);
        }
    }
    return crc;
}

// crc-10 needs special bit level works, as it not byte aligned
static constexpr u16 CRC10_POLY = 0x233;     // x^10+x^9+x^5+x^4+x+1, low 10 bits
static constexpr u16 CRC10_TOPBIT = 1u << 9; // bit 9 = MSB of a 10-bit register
static constexpr u16 CRC10_MASK = 0x3FF;     // keep register to 10 bits

static inline void crc10PushBit(u16& reg, int bit) {
    u16 msb = (reg & CRC10_TOPBIT) ? 1 : 0;
    reg = static_cast<u16>(((reg << 1) | bit) & CRC10_MASK);
    if (msb)
        reg ^= CRC10_POLY;
}

u16 computeCRC10(const std::vector<u8>& data) {
    u16 reg = 0;
    for (u8 byte : data)
        for (int i = 7; i >= 0; --i)
            crc10PushBit(reg, (byte >> i) & 1);
    for (int i = 0; i < 10; ++i) // append 10 zero bits, then divide
        crc10PushBit(reg, 0);
    return reg;
}

u16 checkCRC10(const std::vector<u8>& payload, u16 remainder) {
    u16 reg = 0;
    for (u8 byte : payload)
        for (int i = 7; i >= 0; --i)
            crc10PushBit(reg, (byte >> i) & 1);
    for (int i = 9; i >= 0; --i) // now push the received 10-bit CRC itself
        crc10PushBit(reg, (remainder >> i) & 1);
    return reg;
}

// compute tail
std::vector<u8> computeTail(const std::vector<u8>& payload, Scheme scheme) {
    switch (scheme) {
    case Scheme::CHECKSUM: {
        u16 c = computeChecksum(payload);
        return {static_cast<u8>(c >> 8), static_cast<u8>(c & 0xFF)};
    }
    case Scheme::CRC8: {
        u8 crc = computeCRC8(payload);
        return {crc};
    }
    case Scheme::CRC16: {
        u16 crc = computeCRC16(payload);
        return {static_cast<u8>(crc >> 8), static_cast<u8>(crc & 0xFF)};
    }
    case Scheme::CRC32: {
        u32 crc = computeCRC32(payload);
        return {static_cast<u8>(crc >> 24), static_cast<u8>(crc >> 16), static_cast<u8>(crc >> 8),
                static_cast<u8>(crc)};
    }
    case Scheme::CRC10: {
        u16 crc = computeCRC10(payload); // already 10 bits, top 6 bits of the field unused
        return {static_cast<u8>((crc >> 8) & 0x03), static_cast<u8>(crc & 0xFF)};
    }
    }
    return {};
}

bool verifyCodeword(const std::vector<u8>& codeword, Scheme scheme) {
    switch (scheme) {
    case Scheme::CHECKSUM:
        return computeChecksum(codeword) == 0;
    case Scheme::CRC8:
        return computeCRC8(codeword) == 0;
    case Scheme::CRC16:
        return computeCRC16(codeword) == 0;
    case Scheme::CRC32:
        return computeCRC32(codeword) == 0;
    case Scheme::CRC10: {
        std::size_t ts = tailSize(Scheme::CRC10);
        if (codeword.size() < ts)
            return false;
        std::vector<u8> payload(codeword.begin(), codeword.end() - static_cast<long>(ts));
        std::vector<u8> tailBytes(codeword.end() - static_cast<long>(ts), codeword.end());
        u16 receivedCrc = static_cast<u16>(((tailBytes[0] & 0x03) << 8) | tailBytes[1]);
        return checkCRC10(payload, receivedCrc) == 0;
    }
    }
    return false;
}

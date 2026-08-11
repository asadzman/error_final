#pragma once
#include "common.hpp"
#include <vector>

// ---------------- 16-bit Internet checksum ----------------
// Sums 16-bit words with end-around carry (1's complement addition), then
// complements the result. Works both to *generate* the checksum (call on the
// payload alone) and to *verify* it (call on payload+checksum; result should
// be 0 if there were no bit errors).
u16 computeChecksum(const std::vector<u8>& data);

// ---------------- Generic bit-serial CRC ----------------
// `poly` holds only the low `width` bits of the generator polynomial (the
// implicit leading coefficient x^width is represented by the register width
// itself). Bit-serial (not table driven) so it stays correct for widths that
// aren't multiples of 8, like CRC-10.

// Encode side: divide payload (with `width` zero bits appended) by the
// generator; returns the `width`-bit remainder to transmit as the CRC.
u32 computeCRCEncode(const std::vector<u8>& payload, u32 poly, int width);

// Check side: divide payload (with the `width`-bit `remainder` appended,
// MSB first) by the generator; returns 0 if no error is detected.
u32 computeCRCCheck(const std::vector<u8>& payload, u32 remainder, u32 poly, int width);

// Pack/unpack a `width`-bit CRC value into `numBytes` bytes, left-justified
// (so widths that aren't multiples of 8, e.g. CRC-10, still round-trip).
std::vector<u8> crcToBytes(u32 crc, int width, std::size_t numBytes);
u32 bytesToCrc(const std::vector<u8>& bytes, int width);

// ---------------- High level, scheme-agnostic API ----------------
// Given a (padded) payload, compute the tail bytes to append for `scheme`.
std::vector<u8> computeTail(const std::vector<u8>& payload, Scheme scheme);

// Given a full codeword (payload + tail) as received, return true if no
// error was detected by `scheme`.
bool verifyCodeword(const std::vector<u8>& codeword, Scheme scheme);

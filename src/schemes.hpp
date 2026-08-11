#pragma once
#include "common.hpp"

#include <vector>

u16 computeChecksum(const std::vector<u8>& data);
u8 computeCRC8(const std::vector<u8>& data);
u16 computeCRC16(const std::vector<u8>& data);
u32 computeCRC32(const std::vector<u8>& data);
u16 computeCRC10(const std::vector<u8>& data);
u16 checkCRC10(const std::vector<u8>& payload, u16 remainder);

// generic compute tail
std::vector<u8> computeTail(const std::vector<u8>& payload, Scheme scheme);

bool verifyCodeword(const std::vector<u8>& codeword, Scheme scheme);

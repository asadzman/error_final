#pragma once
#include "common.hpp"
#include <cstdint>
#include <random>
#include <vector>

// A pre-computed set of bit positions. Lets the *same* error be applied to
// several codewords (required for a fair checksum-vs-CRC head-to-head).
struct ErrorPattern {
    std::vector<int> bits; // bit indices: byte = bits/8, LSB-first within byte
    static ErrorPattern generate(std::size_t totalBytes, ErrorType type, int param,
                                 std::mt19937& rng);
    void applyTo(std::vector<u8>& data) const;
};

void seedGlobalRng(std::uint32_t seed);
bool shouldInjectError(double probability);
bool shouldInjectError(double probability, std::mt19937& rng);
void injectError(std::vector<u8>& data, ErrorType type, int param);
void injectError(std::vector<u8>& data, ErrorType type, int param, std::mt19937& rng);

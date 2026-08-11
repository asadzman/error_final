#include "errors.hpp"
#include <random>
#include <unordered_set>
#include <stdexcept>

// anonymous namespace. fn private to this file
namespace {
    std::mt19937& rng() {
        static std::mt19937 gen(std::random_device{}());
        return gen;
    }

    inline void flipBit(std::vector<u8>& data, int bitPos) {
        data[bitPos / 8] ^= static_cast<u8>(1u << (bitPos % 8));
    }
}

void injectErrorSingleBit(std::vector<u8>& data) {
    if (data.empty()) return;
    std::uniform_int_distribution<int> bit_choose(0, static_cast<int>(data.size()) * 8 - 1);
    flipBit(data, bit_choose(rng()));
}

void injectErrorTwoIsolated(std::vector<u8>& data) {
    if (data.size() < 2) return;
    int totalBits = static_cast<int>(data.size()) * 8;
    std::uniform_int_distribution<int> bit_choose(0, totalBits - 1);

    int pos1 = bit_choose(rng());
    int pos2 = bit_choose(rng());
    // keep them atlest 2 position apart
    while (pos2 == pos1 || std::abs(pos2 - pos1) < 2) {
        pos2 = bit_choose(rng());
    }
    flipBit(data, pos1);
    flipBit(data, pos2);
}

void injectErrorOddNumber(std::vector<u8>& data, int num_errors) {
    if (num_errors % 2 == 0)
        throw std::invalid_argument("injectErrorOddNumber: num_errors must be odd");
    int totalBits = static_cast<int>(data.size()) * 8;
    if (num_errors > totalBits)
        throw std::invalid_argument("injectErrorOddNumber: num_errors exceeds available bits");

    std::uniform_int_distribution<int> bit_choose(0, totalBits - 1);
    std::unordered_set<int> chosen;
    while (static_cast<int>(chosen.size()) < num_errors) {
        chosen.insert(bit_choose(rng()));
    }
    for (int pos : chosen) flipBit(data, pos);
}

void injectErrorBurst(std::vector<u8>& data, int burst_length) {
    if (data.empty()) return;
    int totalBits = static_cast<int>(data.size()) * 8;
    if (burst_length < 2) burst_length = 2;
    if (burst_length > totalBits) burst_length = totalBits;

    std::uniform_int_distribution<int> start_choose(0, totalBits - burst_length);
    int start = start_choose(rng());

    // first and last bit are always error
    std::bernoulli_distribution coin(0.5);
    flipBit(data, start);
    flipBit(data, start + burst_length - 1);
    for (int i = 1; i < burst_length - 1; ++i) {
        if (coin(rng())) flipBit(data, start + i);
    }
}

bool shouldInjectError(double probability) {
    std::bernoulli_distribution coin(probability);
    return coin(rng());
}

void injectError(std::vector<u8>& data, ErrorType type, int param) {
    switch (type) {
        case ErrorType::NONE:         return;
        case ErrorType::SINGLE_BIT:   injectErrorSingleBit(data); return;
        case ErrorType::TWO_ISOLATED: injectErrorTwoIsolated(data); return;
        case ErrorType::ODD:          injectErrorOddNumber(data, param % 2 == 1 ? param : param + 1); return;
        case ErrorType::BURST:        injectErrorBurst(data, param); return;
    }
}

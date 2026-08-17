#include "errors.hpp"
#include <cstdlib>
#include <stdexcept>
#include <unordered_set>

namespace {
std::mt19937& globalRng() {
    static std::mt19937 gen(std::random_device{}());
    return gen;
}
void flipBit(std::vector<u8>& data, int bitPos) {
    data[bitPos / 8] ^= static_cast<u8>(1u << (bitPos % 8));
}
} // namespace

void seedGlobalRng(std::uint32_t seed) { globalRng().seed(seed); }

ErrorPattern ErrorPattern::generate(std::size_t totalBytes, ErrorType type, int param,
                                    std::mt19937& rng) {
    ErrorPattern pat;
    const int totalBits = static_cast<int>(totalBytes) * 8;
    if (totalBits <= 0 || type == ErrorType::NONE) return pat;
    std::uniform_int_distribution<int> bit(0, totalBits - 1);

    switch (type) {
    case ErrorType::SINGLE_BIT:
        pat.bits.push_back(bit(rng));
        break;

    case ErrorType::TWO_ISOLATED: {
        if (totalBits < 2) throw std::invalid_argument("frame too small for two errors");
        int p1 = bit(rng), p2 = bit(rng);
        for (int guard = 0; p2 == p1 && guard < 1000; ++guard) p2 = bit(rng);
        if (p2 == p1) p2 = (p1 + 1) % totalBits; // deterministic fallback
        pat.bits = {p1, p2};
        break;
    }
    case ErrorType::ODD: {
        int k = (param % 2 == 1) ? param : param + 1;
        if (k > totalBits) k = (totalBits % 2 == 1) ? totalBits : totalBits - 1;
        if (k <= 0) throw std::invalid_argument("frame too small for odd errors");
        std::unordered_set<int> chosen;
        while (static_cast<int>(chosen.size()) < k) chosen.insert(bit(rng));
        pat.bits.assign(chosen.begin(), chosen.end());
        break;
    }
    case ErrorType::BURST: {
        int len = std::max(2, param);
        if (len > totalBits) len = totalBits;
        std::uniform_int_distribution<int> start(0, totalBits - len);
        std::bernoulli_distribution coin(0.5);
        int s = start(rng);
        // By definition, first and last bits of a burst are always corrupted.
        pat.bits.push_back(s);
        pat.bits.push_back(s + len - 1);
        for (int i = 1; i < len - 1; ++i)
            if (coin(rng)) pat.bits.push_back(s + i);
        break;
    }
    case ErrorType::NONE: break;
    }
    return pat;
}

void ErrorPattern::applyTo(std::vector<u8>& data) const {
    for (int b : bits)
        if (b < static_cast<int>(data.size()) * 8) flipBit(data, b);
}

bool shouldInjectError(double probability, std::mt19937& rng) {
    return std::bernoulli_distribution(probability)(rng);
}
bool shouldInjectError(double probability) { return shouldInjectError(probability, globalRng()); }

void injectError(std::vector<u8>& data, ErrorType type, int param, std::mt19937& rng) {
    ErrorPattern::generate(data.size(), type, param, rng).applyTo(data);
}
void injectError(std::vector<u8>& data, ErrorType type, int param) {
    injectError(data, type, param, globalRng());
}

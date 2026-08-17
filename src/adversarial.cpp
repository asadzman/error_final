// adversarial.cpp — builds concrete examples for the report:
//  A) error UNDETECTED by checksum, detected by CRC-32  (16-bit word swap)
//  B) error UNDETECTED by CRC-32, detected by checksum  (GF(2) multiple of the CRC-32 poly)
//  C) error detected by both                            (single-bit flip, sanity check)
#include "common.hpp"
#include "schemes.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <iomanip>

namespace {
std::string hex(const std::vector<u8>& v) {
    std::ostringstream os;
    for (u8 b : v) os << std::hex << std::setfill('0') << std::setw(2) << static_cast<int>(b);
    return os.str();
}
// Flip the bit whose polynomial degree is `deg` (MSB-first stream order,
// matching computeCRC32's bit processing).
void flipDeg(std::vector<u8>& data, int deg) {
    int totalBits = static_cast<int>(data.size()) * 8;
    int s = totalBits - 1 - deg;
    data[s / 8] ^= static_cast<u8>(1u << (7 - (s % 8)));
}
std::vector<u8> appendTail(const std::vector<u8>& p, const std::vector<u8>& t) {
    std::vector<u8> v = p; v.insert(v.end(), t.begin(), t.end()); return v;
}
} // namespace

int main(int argc, char* argv[]) {
    std::string outdir = (argc > 1) ? argv[1] : "out";
    std::filesystem::create_directories(outdir);
    std::mt19937 rng(2026);

    std::vector<u8> payload(64);
    std::uniform_int_distribution<int> byteDist(0, 255);
    for (auto& b : payload) b = static_cast<u8>(byteDist(rng));
    payload = padPayload(payload);

    std::vector<u8> cTail = computeTail(payload, Scheme::CHECKSUM);
    std::vector<u8> rTail = computeTail(payload, Scheme::CRC32);

    std::ostringstream md;
    md << "# Adversarial / constructive examples\n\nBase payload (" << payload.size()
       << " B): `" << hex(payload) << "`\n\n";

    // ---- Case A: checksum-blind, CRC-32 detects (swap two 16-bit words) ----
    auto wordAt = [&](const std::vector<u8>& v, int i) {
        return static_cast<u16>((v[2 * i] << 8) | v[2 * i + 1]);
    };
    int nWords = static_cast<int>(payload.size() / 2);
    std::uniform_int_distribution<int> wDist(0, nWords - 1);
    int a = wDist(rng), b = wDist(rng);
    for (int guard = 0; (a == b || wordAt(payload, a) == wordAt(payload, b)) && guard < 100; ++guard)
        b = wDist(rng);
    if (wordAt(payload, a) == wordAt(payload, b)) payload[2 * b + 1] ^= 0xFF; // force difference
    cTail = computeTail(payload, Scheme::CHECKSUM);
    rTail = computeTail(payload, Scheme::CRC32);

    std::vector<u8> swapped = payload;
    std::swap(swapped[2 * a], swapped[2 * b]);
    std::swap(swapped[2 * a + 1], swapped[2 * b + 1]);

    bool aCsumBlind  = verifyCodeword(appendTail(swapped, cTail), Scheme::CHECKSUM); // true = missed
    bool aCrcDetects = !verifyCodeword(appendTail(swapped, rTail), Scheme::CRC32);   // true = caught
    md << "## Case A: detected by CRC-32, NOT by checksum\n\n"
       << "Swap 16-bit words #" << a << " and #" << b << " (the 16-bit one's-complement sum is "
          "order-independent, so the checksum cannot see it; CRC-32 is position-sensitive).\n\n"
       << "- corrupted payload: `" << hex(swapped) << "`\n"
       << "- checksum verdict: " << (aCsumBlind ? "ACCEPT (error MISSED)" : "reject") << "\n"
       << "- CRC-32 verdict:   " << (aCrcDetects ? "REJECT (error detected)" : "accept") << "\n\n";
    std::cout << "Case A (checksum misses, CRC-32 detects): "
              << (aCsumBlind && aCrcDetects ? "OK" : "FAILED") << '\n';

    // ---- Case B: CRC-32-blind, checksum detects (error = m(x) * g(x)) ----
    const u32 G = 0x04C11DB7u;
    int payloadBits = static_cast<int>(payload.size()) * 8;
    int mDeg = payloadBits - 1 - 32;
    bool bOk = false;
    std::vector<int> flipped;
    for (int attempt = 0; attempt < 50 && !bOk; ++attempt) {
        std::vector<bool> e(payloadBits, false);
        std::bernoulli_distribution coin(0.5);
        for (int i = 0; i <= mDeg; ++i) {
            bool mbit = (i == mDeg) ? true : coin(rng);
            if (!mbit) continue;
            for (int j = 0; j < 32; ++j)          // e(x) += m_i * x^i * g(x)
                if ((G >> j) & 1u) e[i + j] = !e[i + j];
            e[i + 32] = !e[i + 32];               // the x^32 term of g
        }
        flipped.clear();
        std::vector<u8> p2 = payload;
        for (int d = 0; d < payloadBits; ++d)
            if (e[d]) { flipDeg(p2, d); flipped.push_back(d); }

        bool bCrcBlind   = verifyCodeword(appendTail(p2, rTail), Scheme::CRC32);
        bool bCsumDetect = !verifyCodeword(appendTail(p2, cTail), Scheme::CHECKSUM);
        if (bCrcBlind && bCsumDetect) {
            bOk = true;
            md << "## Case B: detected by checksum, NOT by CRC-32\n\n"
               << "Error pattern is a GF(2) multiple of the CRC-32 generator polynomial "
                  "(constructed as m(x)*g(x)), so the CRC-32 residue is unchanged; the 16-bit "
                  "sum still changes.\n\n"
               << "- corrupted payload: `" << hex(p2) << "`\n- flipped poly degrees: ";
            for (int d : flipped) md << d << " ";
            md << "\n- CRC-32 verdict:   ACCEPT (error MISSED)\n"
               << "- checksum verdict: REJECT (error detected)\n\n";
            std::cout << "Case B (CRC-32 misses, checksum detects): OK (" << flipped.size()
                      << " bits flipped)\n";
        }
    }
    if (!bOk) std::cout << "Case B: FAILED to construct (unexpected)\n";

    // ---- Case C: both detect (single-bit flip) ----
    std::vector<u8> p3 = payload;
    p3[0] ^= 0x01;
    bool cBoth = !verifyCodeword(appendTail(p3, cTail), Scheme::CHECKSUM) &&
                 !verifyCodeword(appendTail(p3, rTail), Scheme::CRC32);
    md << "## Case C: detected by both\n\nSingle-bit flip in byte 0.\n\n"
       << "- checksum verdict: " << (cBoth ? "REJECT (detected)" : "?") << "\n"
       << "- CRC-32 verdict:   " << (cBoth ? "REJECT (detected)" : "?") << "\n";
    std::cout << "Case C (both detect single-bit): " << (cBoth ? "OK" : "FAILED") << '\n';

    std::ofstream mdOut(outdir + "/adversarial.md");
    mdOut << md.str();
    std::cout << "Wrote " << outdir << "/adversarial.md\n";
    return 0;
}

// benchmark.cpp — offline evaluation: detection rates, timing, resource use,
// head-to-head checksum vs CRC-32 on the *identical* corrupted payload,
// CSV + Markdown output for the report.
// Usage: ./benchmark [--trials N] [--payload B] [--seed S] [--outdir DIR]
#include "cli.hpp"
#include "common.hpp"
#include "errors.hpp"
#include "schemes.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <sys/resource.h>
#include <vector>

const std::string DEFAULT_OUTPUT_DIR = "out";
const std::uint32_t DEFAULT_SEED = 12345;

namespace {
std::vector<u8> randomPayload(std::size_t n, std::mt19937& rng) {
    std::uniform_int_distribution<int> d(0, 255);
    std::vector<u8> v(n);
    for (auto& b : v)
        b = static_cast<u8>(d(rng));
    return v;
}
struct Result {
    long long detections = 0, trials = 0;
    double encNs = 0, chkNs = 0;
};
} // namespace

int main(int argc, char* argv[]) {
    Cli args(argc, argv);
    if (args.has("help")) {
        std::cerr << "Usage: " << argv[0]
                  << " [--trials N] [--payload B] [--seed S] [--outdir DIR]\n";
        return 0;
    }
    const int trials = static_cast<int>(args.getInt("trials", 2000));
    const std::size_t payloadBytes =
        static_cast<std::size_t>(args.getInt("payload", DEFAULT_PAYLOAD_SIZE));
    const std::string outdir = args.get("outdir", DEFAULT_OUTPUT_DIR);
    std::mt19937 rng(static_cast<std::uint32_t>(args.getInt("seed", DEFAULT_SEED)));

    std::filesystem::create_directories(outdir);

    const std::vector<Scheme> schemes = {Scheme::CHECKSUM, Scheme::CRC8, Scheme::CRC10,
                                         Scheme::CRC16, Scheme::CRC32};
    const std::vector<ErrorType> errorTypes = {ErrorType::SINGLE_BIT, ErrorType::TWO_ISOLATED,
                                               ErrorType::ODD, ErrorType::BURST};

    std::ofstream csv(outdir + "/results.csv");
    csv << "scheme,error_type,error_param,trials,detected,detection_rate,avg_encode_ns,avg_check_"
           "ns\n";

    std::cout << std::left << std::setw(10) << "scheme" << std::setw(14) << "error_type"
              << std::setw(8) << "param" << std::setw(10) << "trials" << std::setw(11) << "detected"
              << std::setw(10) << "rate%" << std::setw(14) << "encode(ns)" << "check(ns)\n"
              << std::string(90, '-') << '\n';

    for (Scheme scheme : schemes) {
        for (ErrorType et : errorTypes) {
            int param = (et == ErrorType::ODD) ? 3 : (et == ErrorType::BURST ? 5 : 0);
            Result r;
            for (int t = 0; t < trials; ++t) {
                std::vector<u8> payload = padPayload(randomPayload(payloadBytes, rng));
                auto t0 = std::chrono::high_resolution_clock::now();
                std::vector<u8> tail = computeTail(payload, scheme);
                auto t1 = std::chrono::high_resolution_clock::now();
                std::vector<u8> codeword = payload;
                codeword.insert(codeword.end(), tail.begin(), tail.end());
                injectError(codeword, et, param, rng);
                auto t2 = std::chrono::high_resolution_clock::now();
                bool ok = verifyCodeword(codeword, scheme);
                auto t3 = std::chrono::high_resolution_clock::now();
                r.trials++;
                if (!ok)
                    r.detections++;
                r.encNs += std::chrono::duration<double, std::nano>(t1 - t0).count();
                r.chkNs += std::chrono::duration<double, std::nano>(t3 - t2).count();
            }
            double rate = 100.0 * r.detections / r.trials;
            double avgEnc = r.encNs / r.trials, avgChk = r.chkNs / r.trials;

            std::cout << std::left << std::setw(10) << schemeName(scheme) << std::setw(14)
                      << errorTypeName(et) << std::setw(8) << param << std::setw(10) << r.trials
                      << std::setw(11) << r.detections << std::setw(10) << std::fixed
                      << std::setprecision(2) << rate << std::setw(14) << std::setprecision(1)
                      << avgEnc << avgChk << '\n';
            csv << schemeName(scheme) << ',' << errorTypeName(et) << ',' << param << ',' << r.trials
                << ',' << r.detections << ',' << std::fixed << std::setprecision(4) << rate << ','
                << avgEnc << ',' << avgChk << '\n';
        }
    }
    csv.close();

    // ---- Head-to-head: the SAME error pattern applied to both codewords ----
    std::cout << "\n---- Checksum vs CRC-32, identical corrupted payload ----\n";
    std::ofstream csv2(outdir + "/checksum_vs_crc32.csv");
    csv2 << "error_type,error_param,trials,both,checksum_only,crc_only,neither\n";
    std::cout << std::left << std::setw(14) << "error_type" << std::setw(8) << "param"
              << std::setw(8) << "both" << std::setw(14) << "checksum_only" << std::setw(10)
              << "crc_only" << "neither\n";

    for (ErrorType et : errorTypes) {
        int param = (et == ErrorType::ODD) ? 3 : (et == ErrorType::BURST ? 5 : 0);
        long long both = 0, checksumOnly = 0, crcOnly = 0, neither = 0;
        for (int t = 0; t < trials; ++t) {
            std::vector<u8> payload = padPayload(randomPayload(payloadBytes, rng));
            std::vector<u8> cTail = computeTail(payload, Scheme::CHECKSUM);
            std::vector<u8> rTail = computeTail(payload, Scheme::CRC32);
            std::vector<u8> cCw = payload;
            cCw.insert(cCw.end(), cTail.begin(), cTail.end());
            std::vector<u8> rCw = payload;
            rCw.insert(rCw.end(), rTail.begin(), rTail.end());

            // Generate ONE pattern over the shared payload bits, apply to both.
            ErrorPattern pat = ErrorPattern::generate(payload.size(), et, param, rng);
            pat.applyTo(cCw);
            pat.applyTo(rCw);

            bool cDet = !verifyCodeword(cCw, Scheme::CHECKSUM);
            bool rDet = !verifyCodeword(rCw, Scheme::CRC32);
            if (cDet && rDet)
                both++;
            else if (cDet)
                checksumOnly++;
            else if (rDet)
                crcOnly++;
            else
                neither++;
        }
        std::cout << std::left << std::setw(14) << errorTypeName(et) << std::setw(8) << param
                  << std::setw(8) << both << std::setw(14) << checksumOnly << std::setw(10)
                  << crcOnly << neither << '\n';
        csv2 << errorTypeName(et) << ',' << param << ',' << trials << ',' << both << ','
             << checksumOnly << ',' << crcOnly << ',' << neither << '\n';
    }
    csv2.close();

    return 0;
}

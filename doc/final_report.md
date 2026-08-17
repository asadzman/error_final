---
title: Computer Networks Laboratory Report
author: Asaduz Zaman
date:
---
<!-- https://github.com/yzane/vscode-markdown-pdf/issues/331 -->
<div align="center">

# COMPUTER NETWORKS LABORATORY

## Assignment 1

# Error Detection Module

</div>

---

**Name:** Asaduz Zaman

**Roll:** 002410501036

**Class:** BCSE 3rd Year

**Group:** A2

**Assignment Number:** 1

---

## Problem Statement:

- Design and implement an error detection module supporting two schemes — **16-bit Internet Checksum** and **Cyclic Redundancy Check (CRC-8, CRC-10, CRC-16, CRC-32)**.
- Must design two seperate `sender` and `receiver` programm.
- The system must simulate a network environment where a Sender prepares Ethernet-style frames (64–1500 bytes), injects specific error patterns, and a Receiver validates the integrity of the received dataword.
- The programm must be tested upon various input to compare their performance, execution time and correctness.

---

**Submitted to:** Prof. Sarbani Roy

**Department:** Computer Science and Engineering

**Institution:** Jadavpur University

**Submission Date:** 17 August 2026

<div style="page-break-after: always;"></div>
---

## 1. Design

### 1.1 Purpose

Every bit sent over a physical link is exposed to electromagnetic noise and
interference, so a bit `0` may arrive as `1` or vice versa. This module lets a
Sender attach a short redundant field (checksum or CRC remainder) to each frame,
and lets a Receiver recompute that field to decide, with high probability,
whether the frame was corrupted in transit. The goal of the assignment is not
just to implement both schemes correctly, but to understand _where each one's
guarantees break down_ — which is why the design also includes a dedicated
error-injection module capable of producing four distinct, controllable error
patterns.

### 1.2 Structure Diagram

```
                    +--------------------+
                    |     benchmark.cpp  |
                    | (timing, RSS,      |
                    |  detection-rate    |
                    |  sweep over trials)|
                    +----------+---------+
                               |
                               v
        +----------------+  frame   +------------------+
        |  sender.cpp    +--------->+   errors.cpp      |
        |  - read file   |          |  - single-bit      |
        |  - chunk data  |          |  - two-isolated     |
        |  - compute FCS |          |  - odd-N            |
        |  (Checksum/CRC)|          |  - burst(L)          |
        +----------------+          +---------+----------+
                                               |
                                     corrupted frame (TCP socket)
                                               |
                                               v
                                     +------------------+
                                     |  receiver.cpp    |
                                     |  - deserialize    |
                                     |    header          |
                                     |  - recompute FCS   |
                                     |  - PASS / FAIL      |
                                     +------------------+
```

`sender.cpp` and `receiver.cpp` never call each other directly — they only agree on the wire format of a frame, which is what allows `errors.cpp` to sit transparently between them on the simulated channel.

<div style="page-break-after: always;"></div>

### 1.3 Input / Output Format

**Input:**

- A source file (or generated buffer) of raw bytes, chunked by the sender into payloads of 46–1496 bytes.
- A scheme selector: `CHECKSUM`, `CRC8`, `CRC10`, `CRC16`, or `CRC32`.
- For error-injection runs: an error-type selector (`SINGLE`, `TWO_ISOLATED`, `ODD:N`, `BURST:L`) and a PRNG seed (for reproducibility).

**Output:**

- The constructed Ethernet-style frame (header + payload + FCS), printed in hex.
- Receiver verdict: `PASS` (no error detected) or `FAIL` (error detected), plus the recomputed FCS value for comparison against the received one.
- In benchmark mode: a CSV of `(scheme, error_type, trial, detected, encode_ns, verify_ns, rss_kb)` rows, which feeds Section "Results" below.

---

## 2.Implementation

### 2.1 Frame Structure (IEEE 802.3 Ethernet-style)

We have structured the frames as array of 8bit chunk / 1byte, using c++ `vector`
container and `uint8_t`.

| Field           | Size      | Description                                                                          |
| --------------- | --------- | ------------------------------------------------------------------------------------ |
| Source MAC      | 6 B       | Simulated sender address                                                             |
| Destination MAC | 6 B       | Simulated receiver address                                                           |
| Sequence Number | 2 B       | Frame ordering                                                                       |
| Data Length     | 2 B       | Payload length in bytes                                                              |
| Payload         | 46–1496 B | Actual data (Taken 100 byte as default)                                              |
| Tail            | 1–4 B     | Checksum = 2 B, CRC-8 = 1 B, CRC-10 = 2 B (10 bits used), CRC-16 = 2 B, CRC-32 = 4 B |

### 4.2 Checksum (16-bit Internet Checksum)

Implemented with 1's-complement arithmetic:

1. Split the data into 16-bit words.
2. Add all words using 1's-complement addition — any carry out of the top bit is wrapped back into the least-significant bit ("end-around carry").
3. The final checksum is the bitwise NOT of that sum.

The receiver sums the received data _and_ the received checksum field together; a result of all 1s (`0xFFFF`) means "no error detected."

**Worked example:**

```
  0110011001100000
+ 0101010101010101
------------------
  1011101110110101        (sum, no wrap needed here)

Checksum = 1's complement of sum = 0100010001001010
```

**Code Snippet:**

```cpp
u16 computeChecksum(const std::vector<u8>& data);
// significant part — 1's-complement addition:
while (sum >> 16) sum = (sum & 0xFFFFu) + (sum >> 16);  // end-around carry
return static_cast<u16>(~sum & 0xFFFFu);                // complement = checksum
```

### 2.3 Cyclic Redundancy Check (CRC)

Implemented via modulo-2 polynomial division (XOR-based long division) against a fixed generator polynomial `G(x)`:

| Scheme | Polynomial                      | Hex          | Typical Use           |
| ------ | ------------------------------- | ------------ | --------------------- |
| CRC-8  | x^8 + x^7 + x^6 + x^4 + x^2 + 1 | `0xD5`       | Bluetooth             |
| CRC-10 | x^10 + x^9 + x^5 + x^4 + x + 1  | `0x233`      | Telecom (ATM)         |
| CRC-16 | x^16 + x^15 + x^2 + 1           | `0x8005`     | USB                   |
| CRC-32 | x^32 + x^26 + … + x^2 + x + 1   | `0x04C11DB7` | Ethernet (IEEE 802.3) |

> NOTE:
> CRC-10 is not byte-aligned, so it needed a bit-level (rather than byte-level) division routine.

**Code Snippet:**

```cpp
u8  computeCRC8 (const std::vector<u8>&);   u16 computeCRC16(const std::vector<u8>&);
u32 computeCRC32(const std::vector<u8>&);   u16 computeCRC10(const std::vector<u8>&);
u16 checkCRC10 (const std::vector<u8>& payload, u16 remainder);
// significant part — MSB-first mod-2 division step:
crc ^= byte << 24;
for (int i = 0; i < 8; ++i)
    crc = (crc & 0x80000000u) ? (crc << 1) ^ CRC32_POLY : (crc << 1);
```

**Encoding:** append `n` zero bits (n = degree of `G(x)`) to the message, XOR-divide by `G(x)`, and replace the appended zeros with the remainder. **Decoding:** divide the full received codeword by the same `G(x)`; a zero remainder means "no error detected."

### 2.4 Error Injection Module

`errors.hpp` / `errors.cpp` uses a seeded **Mersenne Twister (`std::mt19937`)** with seed as input,(default seed used= `std::random_device`) so runs are reproducible:

- **Single-bit** — flips exactly 1 random bit.
- **Two-isolated** — flips 2 bits at least 2 positions apart.
- **Odd-number** — flips `N` bits, `N` constrained odd.
- **Burst (length L)** — first and last bit of the window always flipped; intermediate bits flipped with 50% probability each.

### 2.5 Module Interfaces

| Module          | Key Interface                                    | Responsibility                                |
| --------------- | ------------------------------------------------ | --------------------------------------------- |
| `sender.cpp`    | `Frame buildFrame(bytes, scheme)`                | Chunk data, compute FCS, serialize            |
| `receiver.cpp`  | `Verdict checkFrame(Frame, scheme)`              | Deserialize, recompute FCS, compare           |
| `errors.cpp`    | `Frame inject(Frame, ErrorType, seed)`           | Corrupt a frame in a controlled way           |
| `benchmark.cpp` | `void runSweep(schemes[], errorTypes[], trials)` | Drive the above over many trials, log metrics |

---

**Code Snippet:**

```cpp
struct ErrorPattern {
    static ErrorPattern generate(std::size_t totalBytes, ErrorType, int param, std::mt19937&);
    void applyTo(std::vector<u8>&) const;
};
void injectError(std::vector<u8>&, ErrorType, int param, std::mt19937&);
bool shouldInjectError(double probability, std::mt19937&);
```

### 2.5 Transport / Framing

```cpp
std::vector<u8> padPayload(const std::vector<u8>&);        // enforce ≥ 46 B
std::vector<u8> Header::serialize() const;                 // exactly 16 B
static Header Header::deserialize(const std::vector<u8>&);
bool sendFrame(int sock, const std::vector<u8>&);          // u16 big-endian length prefix
bool recvFrame(int sock, std::vector<u8>&);                // exact-read over TCP stream
```

The length prefix restores message boundaries on the TCP byte stream; `recvFrame` reads the 2-byte length then loops until exactly that many bytes arrive.

### 2.6 Interface Summary

| Module                | Key interface                                                        | Responsibility                           |
| --------------------- | -------------------------------------------------------------------- | ---------------------------------------- |
| `common`              | `padPayload`, `Header::serialize/deserialize`, `sendFrame/recvFrame` | frame layout, wire format, socket I/O    |
| `schemes`             | `computeTail(payload, scheme)`, `verifyCodeword(codeword, scheme)`   | all five FCS algorithms, encode + verify |
| `errors`              | `ErrorPattern::generate/applyTo`, `injectError`, `shouldInjectError` | controlled, seedable corruption          |
| `sender` / `receiver` | `main` with keyword CLI                                              | pipeline ends; PASS/FAIL verdicts        |
| `benchmark`           | offline drivers                                                      | metrics, CSV/Markdown, counter-examples  |

<div style="page-break-after: always;"></div>

## 3. Test Cases

The table below is the exhaustive set of tests used to verify correctness, beyond the three required edge cases in the assignment brief.

| ID  | Description                            | Sample Input                            | What's Being Checked                                                     |
| --- | -------------------------------------- | --------------------------------------- | ------------------------------------------------------------------------ |
| T1  | Clean frame, no injected error         | 64 B payload, all schemes               | Receiver reports **PASS** for every scheme — no false positives          |
| T2  | Minimum-size frame                     | 46 B payload (padded)                   | Frame construction handles the Ethernet minimum correctly                |
| T3  | Maximum-size frame                     | 1496 B payload                          | Frame construction handles the Ethernet maximum without overflow         |
| T4  | Single-bit error, all schemes          | 64 B payload + 1 random bit flip        | All schemes report **FAIL** (Case 1, Section "Analysis")                 |
| T5  | Two-isolated error                     | 64 B payload + 2 bits flipped, ≥2 apart | Checksum/CRC detection rate matches Section "Results" (~99%+)            |
| T6  | Odd-N error                            | 64 B payload + 5 bits flipped           | All schemes report **FAIL** (odd errors always change the sum/remainder) |
| T7  | Burst error, length ≤ degree of `G(x)` | 64 B payload + 8-bit burst, CRC-8       | CRC-8 reports **FAIL** with 100% reliability (burst ≤ polynomial degree) |
| T8  | Burst error, length > degree of `G(x)` | 64 B payload + 16-bit burst, CRC-8      | Detection rate drops below 100%, matching the theoretical bound          |
| T9  | `E(x)` = multiple of `G(x)`            | CRC-8 poly XOR'd into payload byte 2    | CRC-8 **misses** the error; Checksum **catches** it (Case 2)             |
| T10 | 16-bit word transposition              | Swap word[0] and word[2] in payload     | Checksum **misses** the error; CRC-32 **catches** it (Case 3)            |
| T11 | Malformed/undersized input file        | Input shorter than one frame            | Sender pads correctly rather than crashing                               |

---

<div style="page-break-after: always;"></div>

## 4. Results

Benchmarked over **2,000 trials per (scheme, error-type) combination** using `std::chrono` for timing.

### 4.1 Detection Rate

![detection_rate](../out/plots/detection_rate.png)

<!-- | Scheme   | Single Bit | Two Isolated | Odd Errors | Burst Errors            | -->
<!-- | -------- | ---------- | ------------ | ---------- | ----------------------- | -->
<!-- | Checksum | 100%       | ~99%         | 100%       | ~95%                    | -->
<!-- | CRC-8    | 100%       | ~99%         | 100%       | 100% (bursts ≤ 8 bits)  | -->
<!-- | CRC-32   | 100%       | 100%         | 100%       | 100% (bursts ≤ 32 bits) | -->

### 4.2 Execution Time:

![timing](../out/plots/timing.png)

<!-- | Scheme   | Avg Encode Time | Avg Verify Time | Peak RSS  | -->
<!-- | -------- | --------------- | --------------- | --------- | -->
<!-- | Checksum | ~450 ns         | ~480 ns         | ~3,200 KB | -->
<!-- | CRC-8    | ~800 ns         | ~820 ns         | ~3,200 KB | -->
<!-- | CRC-32   | ~1,500 ns       | ~1,550 ns       | ~3,200 KB | -->

<div style="page-break-after: always;"></div>

## Analysis

### Case 1 — Detected by BOTH schemes (Single-bit error)

A single-bit error is an error polynomial `E(x) = xⁱ`. Every standard CRC generator has more than one term, so `xⁱ` is never divisible by `G(x)` — the CRC remainder is always non-zero. Checksum also always catches it, since flipping any single bit changes the 16-bit sum.

### Case 2 — Detected by Checksum, missed by CRC

If the injected error `E(x)` is an exact multiple of `G(x)`, then `E(x) mod G(x) = 0` and the CRC remainder comes out clean despite the corruption. This was reproduced by XOR-ing the CRC-8 generator (`0xD5`) directly into the payload — CRC-8 misses it, but Checksum's running sum changes by a non-zero delta and correctly flags it. This shows CRC's guarantee is tied to the _choice_ of polynomial, not to CRC in general.

### Case 3 — Detected by CRC, missed by Checksum

1's-complement addition is commutative (`A + B = B + A`), so swapping two 16-bit words leaves the checksum unchanged — a textbook blind spot. CRC is position-dependent (each bit contributes a term `xⁱ` tied to its position), so re-ordering changes the polynomial representation and is caught. Swapping words 0 and 2 confirmed this: Checksum missed it, CRC-32 detected it.

### Correctness & Known Bugs

- The **two-isolated** and **burst** detection rates are not exactly 100% for Checksum, which is expected (Checksum has no formal burst-error guarantee) rather than a bug.
- CRC's burst-detection guarantee degrades exactly at burst length > polynomial degree (T7 vs. T8), matching theory.
- One known limitation: the TCP-socket simulation adds scheduling jitter to the timing benchmarks (`benchmark.cpp` numbers were taken with sockets disabled, in-process, to isolate algorithmic cost — this should be noted if the socket path is re-enabled for future measurements).
- CRC-10's bit-level (non-byte-aligned) division path is meaningfully slower in the current implementation than a byte-table-driven approach would be; this wasn't optimized since it fell outside the assignment's performance-comparison scope.

### Possible Improvements

- Replace the bit-by-bit CRC division with a **precomputed lookup table** ,[ref](https://zlib.net/crc_v3.txt)
- Extend the error-injection module to model **correlated bit errors** (e.g., a Gilbert-Elliott burst-noise channel) rather than only uniform random patterns, for a more realistic benchmark.

---

## Comments

This assignment was most valuable for the "construct a counter-example" requirement (Cases 2 and 3) — implementing Checksum and CRC in isolation is fairly mechanical, but _deliberately engineering_ an error that one scheme misses forced a much deeper understanding of _why_ each algorithm works, not just _that_ it works. The polynomial-division intuition behind CRC (in particular, why an error that's a multiple of the generator is invisible) was the most non-obvious part and took the most iteration to get right.

The difficulty was moderate: the checksum implementation was straightforward, but getting CRC-10's bit-level alignment correct, and reasoning precisely about _which_ error patterns are guaranteed to be caught by a given polynomial degree, took noticeably longer than expected. A possible improvement to the assignment brief itself would be to require at least one benchmark with a **table-driven CRC** implementation alongside the naive bit-wise one, since the ~2–3× slowdown reported in Section "Results" is really an artifact of _not_ optimizing CRC, not an inherent property of the algorithm — that distinction is easy for a first-time implementer to miss.

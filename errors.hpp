#pragma once
#include "common.hpp"
#include <vector>

void injectErrorSingleBit(std::vector<u8>& data);

void injectErrorTwoIsolated(std::vector<u8>& data);

void injectErrorOddNumber(std::vector<u8>& data, int num_errors);

void injectErrorBurst(std::vector<u8>& data, int burst_length);

// dispatcher for error injections
void injectError(std::vector<u8>& data, ErrorType type, int param);

bool shouldInjectError(double probability);

CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra

SRC_DIR   = src
BUILD_DIR = build
OUT_DIR   = out

COMMON_OBJS = $(BUILD_DIR)/common.o $(BUILD_DIR)/schemes.o $(BUILD_DIR)/errors.o
BINS = $(BUILD_DIR)/sender $(BUILD_DIR)/receiver $(BUILD_DIR)/benchmark $(BUILD_DIR)/adversarial

.PHONY: all clean bench plots report

all: $(BINS)

$(BUILD_DIR)/sender: $(BUILD_DIR)/sender.o $(COMMON_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

$(BUILD_DIR)/receiver: $(BUILD_DIR)/receiver.o $(COMMON_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

$(BUILD_DIR)/benchmark: $(BUILD_DIR)/benchmark.o $(COMMON_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

$(BUILD_DIR)/adversarial: $(BUILD_DIR)/adversarial.o $(COMMON_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

# recompile on any header change; build/ created if missing
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp $(wildcard $(SRC_DIR)/*.hpp) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(OUT_DIR):
	mkdir -p $(OUT_DIR)/plots

bench: $(BUILD_DIR)/benchmark $(OUT_DIR)
	$(BUILD_DIR)/benchmark

plots: $(OUT_DIR)
	uv run tools/plot_results.py $(OUT_DIR)

# one command -> CSVs + markdown + adversarial examples + graphs
report: bench
	$(BUILD_DIR)/adversarial $(OUT_DIR)
	uv run tools/plot_results_2.py $(OUT_DIR)

clean:
	rm -rf $(BUILD_DIR) $(OUT_DIR)

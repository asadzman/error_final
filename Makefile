CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra

SRC_DIR   = src
BUILD_DIR = build

COMMON_OBJS = $(BUILD_DIR)/common.o $(BUILD_DIR)/schemes.o $(BUILD_DIR)/errors.o

.PHONY: all clean

all: $(BUILD_DIR)/sender $(BUILD_DIR)/receiver $(BUILD_DIR)/benchmark

$(BUILD_DIR)/sender: $(BUILD_DIR)/sender.o $(COMMON_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

$(BUILD_DIR)/receiver: $(BUILD_DIR)/receiver.o $(COMMON_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

$(BUILD_DIR)/benchmark: $(BUILD_DIR)/benchmark.o $(COMMON_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

# compile any src/X.cpp -> build/X.o ; build/ is created if missing
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

clean:
	rm -rf $(BUILD_DIR)

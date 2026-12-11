CXX := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -pedantic -Iinclude -Itests
SOURCES := $(wildcard src/*.cpp)
TEST_SOURCES := $(filter-out src/main.cpp,$(SOURCES)) $(wildcard tests/*.cpp)
BENCH_SOURCES := $(filter-out src/main.cpp,$(SOURCES)) bench/bench.cpp
TARGET := build/route
TEST_TARGET := build/tests
BENCH_TARGET := build/bench

.PHONY: all tests clean

all: $(TARGET) $(TEST_TARGET) $(BENCH_TARGET)

tests: $(TEST_TARGET)

$(TARGET): $(SOURCES) | build
	$(CXX) $(CXXFLAGS) $(SOURCES) -o $(TARGET)

$(TEST_TARGET): $(TEST_SOURCES) | build
	$(CXX) $(CXXFLAGS) $(TEST_SOURCES) -o $(TEST_TARGET)

$(BENCH_TARGET): $(BENCH_SOURCES) | build
	$(CXX) $(CXXFLAGS) -DDIGP_BENCH_FLAGS='"$(CXXFLAGS)"' $(BENCH_SOURCES) -o $(BENCH_TARGET)

build:
	mkdir -p build

clean:
	rm -rf build

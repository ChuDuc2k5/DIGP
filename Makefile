CXX := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -pedantic -Iinclude
SOURCES := $(wildcard src/*.cpp)
TARGET := build/route

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SOURCES) | build
	$(CXX) $(CXXFLAGS) $(SOURCES) -o $(TARGET)

build:
	mkdir -p build

clean:
	rm -rf build

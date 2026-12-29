#   make            build every program into build/
#   make test       run every test
#   make clean      delete everything that was compiled

CXX      ?= g++
# -march=native uses everything this processor can do, so the programs may not
# run on another computer.
CXXFLAGS := -std=c++20 -O3 -march=native -Wall -Wextra -pthread -Iengine
PROGRAMS := $(patsubst tools/%.cpp,build/%,$(wildcard tools/*.cpp))

.PHONY: all test clean
all: $(PROGRAMS)

build/%: tools/%.cpp $(wildcard engine/*.hpp)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@

test:
	$(MAKE) -C tests

clean:
	rm -rf build
	$(MAKE) -C tests clean

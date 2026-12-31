# From the project folder:
#   make -C tests          build and run every test
#   make -C tests play     run only test_play.cpp (same for the others)
#   make -C tests clean    delete the compiled tests

CXX      ?= g++
CXXFLAGS := -std=c++20 -Wall -Wextra -I../engine
DEBUG    := -g -fsanitize=address,undefined
TESTS    := board moves play game evaluate search order nnue perft copenhagen

.PHONY: all clean $(TESTS)
all: $(TESTS)

$(TESTS): %: build/test_%
	@echo "== $@"
	@./$<

# These do a lot of work, so they are optimised instead of sanitized.
build/test_search build/test_order build/test_perft: DEBUG := -O3

build/test_%: test_%.cpp $(wildcard ../engine/*.hpp)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(DEBUG) $< -o $@

clean:
	rm -rf build

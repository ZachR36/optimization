CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Werror -pedantic -Iinclude
TEST_FLAGS = $(CFLAGS) -O0
BENCH_FLAGS = $(CFLAGS) -O2 -fno-tree-vectorize

SOURCES = src/layout.c src/cache.c src/simulated.c src/optimization.c src/supplied.c
TEST_BINARY = build/test_runner
REPORT_BINARY = build/policy_report
BENCH_BINARY = build/benchmark

.PHONY: all clean test test-layout test-cache-core test-replacement \
        test-write-policies test-flush test-simulated-correctness \
        test-simulated-performance test-locality test-unrolling test-simd \
        test-final policy-report benchmark

all: test

build:
	mkdir -p build

$(TEST_BINARY): build $(SOURCES) tests/test_runner.c include/cache_project.h
	$(CC) $(TEST_FLAGS) $(SOURCES) tests/test_runner.c -o $(TEST_BINARY)

$(REPORT_BINARY): build $(SOURCES) tools/policy_report.c include/cache_project.h
	$(CC) $(TEST_FLAGS) $(SOURCES) tools/policy_report.c -o $(REPORT_BINARY)

$(BENCH_BINARY): build $(SOURCES) bench/benchmark.c include/cache_project.h
	$(CC) $(BENCH_FLAGS) $(SOURCES) bench/benchmark.c -o $(BENCH_BINARY)

test-layout: $(TEST_BINARY)
	./$(TEST_BINARY) layout

test-cache-core: $(TEST_BINARY)
	./$(TEST_BINARY) cache-core

test-replacement: $(TEST_BINARY)
	./$(TEST_BINARY) replacement

test-write-policies: $(TEST_BINARY)
	./$(TEST_BINARY) write-policies

test-flush: $(TEST_BINARY)
	./$(TEST_BINARY) flush

test-simulated-correctness: $(TEST_BINARY)
	./$(TEST_BINARY) simulated-correctness

test-simulated-performance: $(TEST_BINARY)
	./$(TEST_BINARY) simulated-performance

test-locality: $(TEST_BINARY)
	./$(TEST_BINARY) locality

test-unrolling: $(TEST_BINARY)
	./$(TEST_BINARY) unrolling

test-simd: $(TEST_BINARY)
	./$(TEST_BINARY) simd

test-final: $(TEST_BINARY)
	./$(TEST_BINARY) final

test: test-layout test-cache-core test-replacement test-write-policies \
      test-flush test-simulated-correctness test-simulated-performance \
      test-locality test-unrolling test-simd test-final

policy-report: $(REPORT_BINARY)
	./$(REPORT_BINARY)

benchmark: $(BENCH_BINARY)
	./$(BENCH_BINARY)

clean:
	rm -rf build

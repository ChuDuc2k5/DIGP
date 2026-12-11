#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"
mkdir -p build

flags=(-std=c++17 -O2 -Wall -Wextra -pedantic -Iinclude -Itests)
if [[ -n "${CI:-}" ]]; then
  flags+=(-Werror)
fi

g++ "${flags[@]}" src/*.cpp -o build/route

test_sources=()
for source in src/*.cpp; do
  if [[ "$source" != "src/main.cpp" ]]; then
    test_sources+=("$source")
  fi
done
g++ "${flags[@]}" "${test_sources[@]}" tests/*.cpp -o build/tests

compiler_flags="${flags[*]}"
g++ "${flags[@]}" "-DDIGP_BENCH_FLAGS=\"$compiler_flags\"" \
  "${test_sources[@]}" bench/bench.cpp -o build/bench

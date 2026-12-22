#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"
mkdir -p build

flags=(-std=c++17 -O2 -Wall -Wextra -pedantic -Iinclude -Itests)
if [[ -n "${CI:-}" ]]; then
  flags+=(-Werror)
fi

case "$(uname -s)" in
  MINGW*|MSYS*)
    platform_link_flags=(-static-libgcc -static-libstdc++)
    g++ "${flags[@]}" -Igfx -DDIGP_GRAPHICS src/*.cpp \
      gfx/graphics_gdi.cpp -o build/route.exe -lgdiplus -lgdi32 -luser32 \
      "${platform_link_flags[@]}"
    ;;
  *)
    platform_link_flags=()
    g++ "${flags[@]}" src/*.cpp -o build/route
    ;;
esac

test_sources=()
for source in src/*.cpp; do
  if [[ "$source" != "src/main.cpp" ]]; then
    test_sources+=("$source")
  fi
done
g++ "${flags[@]}" "${test_sources[@]}" tests/*.cpp -o build/tests \
  "${platform_link_flags[@]}"

compiler_flags="${flags[*]}"
g++ "${flags[@]}" "-DDIGP_BENCH_FLAGS=\"$compiler_flags\"" \
  "${test_sources[@]}" bench/bench.cpp -o build/bench \
  "${platform_link_flags[@]}"

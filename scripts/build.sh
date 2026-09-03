#!/usr/bin/env bash
# Build the Clean Writer deployable static site: compile the writer_web
# generator and emit dist/index.html (a standalone, zero-dependency page whose
# JS is a transpiled copy of the C++ engine).
#
# Aviation law: exit non-zero on any failure, no silent passes. The C++
# compiler is the gate — if the engine doesn't build, no deploy.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

echo "=== clean-writer build ==="
mkdir -p dist build

# 1. Engine gate: the unit tests must pass before anything ships.
echo "--- engine tests ---"
g++ -std=c++17 -I src/kernel/include tests/test_writer.cpp -o build/cw_test
./build/cw_test
g++ -std=c++17 -I src/kernel/include tests/test_port.cpp -o build/port_test
./build/port_test

# 2. Compile the web generator.
echo "--- compile generator ---"
g++ -std=c++17 -O2 \
    -I src/kernel/include -I src/emit/include \
    apps/writer_web/main.cpp \
    -o build/writer_web
g++ -std=c++17 -O2 \
    -I src/kernel/include \
    apps/writer_serve/main.cpp \
    -o build/writer_serve

# 3. Emit the standalone page into dist/.
MUSE_OUT=dist/index.html ./build/writer_web

# 4. Size gate: the deliverable must be provably small. 30MB hard ceiling; a
#    static page is measured in KB. Fail loudly if it regresses past 1MB.
gate() {
  local f="$1"
  local SIZE
  SIZE=$(wc -c < "$f")
  echo "${f}: ${SIZE} bytes"
  if [ "$SIZE" -gt 1048576 ]; then
    echo "FAIL: ${f} exceeds 1MB (${SIZE} bytes)" >&2
    exit 1
  fi
}
gate dist/index.html

echo "=== build complete ==="
ls -la dist/

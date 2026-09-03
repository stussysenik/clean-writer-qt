#!/usr/bin/env bash
# Build the Clean Writer Qt/QML native target (apps/writer_qt).
#
# The engine (muse/writer.h) is the source of truth; this compiles the Qt Quick
# front-end that renders it. Requires the Qt6 dev packages:
#   sudo apt-get install -y qt6-declarative-dev qt6-base-dev qt6-tools-dev
#
# Aviation law: exit non-zero on any failure, no silent passes.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT/apps/writer_qt"

echo "=== clean-writer Qt build ==="
mkdir -p build && cd build

# Configure. qmake6 locates the Qt6 cmake config (provided by qt6-base-dev).
PREFIX="$(qmake6 -query QT_INSTALL_PREFIX 2>/dev/null || echo /usr)"
cmake .. -DCMAKE_PREFIX_PATH="$PREFIX" -DCMAKE_BUILD_TYPE=Release

# Build.
cmake --build . --parallel "$(nproc)"

echo "=== Qt build complete ==="
echo "binary: $(pwd)/writer_qt"
echo
echo "Run with: $(pwd)/writer_qt"

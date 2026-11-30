#!/usr/bin/env bash
# Build (if needed) and launch IGIHU.
set -e
cd "$(dirname "$0")"
if [ ! -x build/igihu ] || [ -n "$(find src CMakeLists.txt -newer build/igihu 2>/dev/null)" ]; then
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
  cmake --build build -j"$(nproc)"
fi
cmake -E copy_directory assets build/assets
exec ./build/igihu

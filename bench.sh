#!/usr/bin/env bash
# Measures how fast the book handles orders, without the network.
# Usage: ./bench.sh [orders]     Without a number: 10,000, 50,000 and 100,000 orders.
set -euo pipefail
cd "$(dirname "$0")"

source scripts/need.sh
need cmake g++ make

echo "Building..."
cmake -B build -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build build -j --target OB_BENCH > /dev/null

./build/OB_BENCH "$@"

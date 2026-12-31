#!/usr/bin/env bash
# The order book in a plain terminal: starts the server and connects you to it.
# Usage: ./book.sh [port]     Press Ctrl-C and everything stops.
set -euo pipefail
cd "$(dirname "$0")"
port=${1:-4000}

command -v nc > /dev/null || { echo "This needs netcat: sudo apt install netcat-openbsd"; exit 1; }

echo "Building..."
cmake -B build -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build build -j --target OB > /dev/null

./build/OB "$port" > /dev/null &
server=$!
trap 'kill "$server" 2> /dev/null || true; wait' EXIT
sleep 0.5
kill -0 "$server" 2> /dev/null || { echo "The server didn't start. Try another port: ./book.sh 4001"; exit 1; }

echo "Try: buy 5 100, sell 5 101, view, trades"
echo "You can't trade with yourself. For a second trader, open another terminal: nc localhost $port"
nc localhost "$port"

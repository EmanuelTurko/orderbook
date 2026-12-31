#!/usr/bin/env bash
# Server, bot and a screen to watch them, all in one terminal.
# Usage: ./demo.sh [port]     Quit the screen with Ctrl-Q and everything stops.
set -euo pipefail
cd "$(dirname "$0")"
port=${1:-4000}

source scripts/need.sh
need cmake g++ make venv

echo "Building..."
cmake -B build -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build build -j --target OB OB_BOT > /dev/null

if ! ui/.venv/bin/python -c "import textual, textual_plotext" 2> /dev/null; then
    echo "Installing the screen (only the first time)..."
    python3 -m venv --clear ui/.venv
    ui/.venv/bin/pip install -q -r ui/requirements.txt
fi

pids=()
trap 'kill "${pids[@]}" 2> /dev/null || true; wait' EXIT

./build/OB "$port" > /dev/null &
pids+=($!)
sleep 0.5
kill -0 "${pids[0]}" 2> /dev/null || { echo "The server didn't start. Try another port: ./demo.sh 4001"; exit 1; }

./build/OB_BOT 127.0.0.1 "$port" 2> /dev/null &
pids+=($!)
sleep 2 # so that there's already something to see

ui/.venv/bin/python ui/display.py "$port"

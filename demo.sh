#!/usr/bin/env bash
# Server, bot and a screen to watch them, all in one terminal.
# Usage: ./demo.sh [port]     Quit the screen (or press Ctrl-C) and everything stops.
set -euo pipefail
cd "$(dirname "$0")"
port=${1:-4000}

echo "Building..."
cmake -B build -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build build -j --target OB OB_BOT > /dev/null

pids=()
trap 'kill "${pids[@]}" 2> /dev/null || true; wait' EXIT

./build/OB "$port" > /dev/null &
pids+=($!)
sleep 0.5
kill -0 "${pids[0]}" 2> /dev/null || { echo "The server didn't start. Try another port: ./demo.sh 4001"; exit 1; }

./build/OB_BOT 127.0.0.1 "$port" 2> /dev/null &
pids+=($!)
sleep 2 # so that there's already something to see

if [ -f ui/client.py ]; then
    if [ ! -d ui/.venv ]; then
        echo "Installing the screen (only the first time)..."
        python3 -m venv ui/.venv
        ui/.venv/bin/pip install -q -r ui/requirements.txt
    fi
    ui/.venv/bin/python ui/display.py "$port"
else
    echo "Connected. Try: view, trades, buy 5 market"
    nc localhost "$port"
fi

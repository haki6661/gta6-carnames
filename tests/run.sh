#!/usr/bin/env bash
# Builds the probe for the PC against a fake game and runs it. Needs gcc and python3; no console.
set -euo pipefail
cd "$(dirname "$0")/.."
python3 tools/carnames.py selftest
python3 tools/carnames.py gen --level high >/dev/null
mkdir -p build
gcc -std=gnu11 -Wall -Wextra -O1 -g -fsanitize=address,undefined -o build/test_probe tests/test_probe.c
./build/test_probe | tail -n 14

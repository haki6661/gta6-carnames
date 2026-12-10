#!/usr/bin/env bash
# Builds the payloads in WSL with the ps5-payload-dev SDK. Loads nothing onto the console.
#   payload/build_wsl.sh [level]      level: medium (default), high or low - see tools/carnames.py
#   payload/build_wsl.sh medium none  the English list as it is, not fitted to a console
#   payload/build_wsl.sh medium <dir>/console-names.tsv   fitted to that console's texts
set -euo pipefail
export PS5_PAYLOAD_SDK="${PS5_PAYLOAD_SDK:-$HOME/ps5/sdk/ps5-payload-sdk}"
if [ -z "${LLVM_CONFIG:-}" ]; then
    for v in 20 19 18 17 16 15; do
        if command -v "llvm-config-$v" >/dev/null 2>&1; then export LLVM_CONFIG="$(command -v "llvm-config-$v")"; break; fi
    done
fi
cd "$(dirname "$0")/.."
python3 tools/carnames.py selftest
python3 tools/carnames.py gen --level "${1:-medium}" ${2:+--console "$2"}
cd payload
make clean >/dev/null
make
ls -la *.elf

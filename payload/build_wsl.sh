#!/usr/bin/env bash
# Builds the payloads in WSL with the ps5-payload-dev SDK. Loads nothing onto the console.
#   payload/build_wsl.sh [level]      level: medium (default), high or low - see tools/carnames.py
#   payload/build_wsl.sh medium none German=build/console-names.tsv
#       one table per further argument: "none" is the English list as it is, a path a table
#       fitted to that console's texts. Without any: none, plus build/console-names.tsv if there.
set -euo pipefail
export PS5_PAYLOAD_SDK="${PS5_PAYLOAD_SDK:-$HOME/ps5/sdk/ps5-payload-sdk}"
if [ -z "${LLVM_CONFIG:-}" ]; then
    for v in 20 19 18 17 16 15; do
        if command -v "llvm-config-$v" >/dev/null 2>&1; then export LLVM_CONFIG="$(command -v "llvm-config-$v")"; break; fi
    done
fi
cd "$(dirname "$0")/.."
python3 tools/carnames.py selftest
lvl="${1:-medium}"; shift || true
args=(); for c in "$@"; do args+=(--console "$c"); done
python3 tools/carnames.py gen --level "$lvl" "${args[@]}"
cd payload
make clean >/dev/null
make
ls -la *.elf

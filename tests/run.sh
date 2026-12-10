#!/usr/bin/env bash
# The table is built for a made-up console (tests/sample): no texts of its own, two entries
# with variants. Builds the probe, the installer and the undo for the PC against a fake game and runs them. Needs gcc and python3; no console.
set -euo pipefail
cd "$(dirname "$0")/.."
python3 tools/carnames.py selftest
python3 tools/carnames.py gen --level high --console tests/sample/console-names.tsv >/dev/null
mkdir -p build
gcc -std=gnu11 -Wall -Wextra -O1 -g -fsanitize=address,undefined -o build/test_probe tests/test_probe.c
./build/test_probe | tail -n 14
python3 tools/carnames.py gen --console none --console Sample=tests/sample/console-names.tsv >/dev/null
gcc -std=gnu11 -Wall -Wextra -O1 -g -fsanitize=address,undefined -o build/test_install tests/test_install.c
./build/test_install | grep -E "^(ok|FAIL|----)|checks failed"
gcc -std=gnu11 -Wall -Wextra -DINPLACE_ONLY -fsyntax-only tests/test_install.c

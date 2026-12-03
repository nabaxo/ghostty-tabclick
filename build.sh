#!/usr/bin/env bash
# Builds build/ghostty-tabclick.so. Needs only gcc (no GTK headers).
set -euo pipefail
here=$(dirname "$(readlink -f "$0")")
mkdir -p "$here/build"
gcc -O2 -Wall -Wextra -shared -fPIC \
  -o "$here/build/ghostty-tabclick.so" \
  "$here/tabclick.c" -ldl
echo "built $here/build/ghostty-tabclick.so"

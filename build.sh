#!/usr/bin/env bash
# Builds build/ghostty-tabclick.so. Needs only a C compiler (no GTK headers):
# gcc by default, or another one via CC, e.g. CC=clang ./build.sh
set -euo pipefail
here=$(dirname "$(readlink -f "$0")")
mkdir -p "$here/build"
"${CC:-gcc}" -O2 -Wall -Wextra -shared -fPIC \
  -o "$here/build/ghostty-tabclick.so" \
  "$here/tabclick.c" -ldl
echo "built $here/build/ghostty-tabclick.so"

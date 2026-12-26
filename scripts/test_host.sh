#!/usr/bin/env bash
# Build and run the host tests for the pure-C game rules (no board needed).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/firmware/build-host"
mkdir -p "$OUT"
cc -std=c11 -Wall -Wextra -Werror -O1 \
   -I"$ROOT/firmware/main" \
   "$ROOT/firmware/test/test_game.c" \
   "$ROOT/firmware/main/game.c" \
   "$ROOT/firmware/main/gesture.c" \
   -o "$OUT/test_game"
"$OUT/test_game"

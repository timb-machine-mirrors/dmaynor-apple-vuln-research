#!/bin/bash
# Build v047_targeted_poc for the current platform.
# No Xcode project required — just CLT.
set -euo pipefail

DIR="$(cd "$(dirname "$0")" && pwd)"
SRC="$DIR/v047_targeted_poc.m"
OUT="$DIR/v047_targeted_poc"

echo "Building v047_targeted_poc..."
clang -framework Foundation -framework IOKit -O2 -fobjc-arc \
      -o "$OUT" "$SRC"

echo "Built: $OUT"
echo ""
echo "Usage:"
echo "  $OUT --check                          # safe: open+close"
echo "  $OUT --calc --length 0x1004           # calculate alloc math"
echo "  $OUT --calc-table                     # all zone boundaries"
echo "  $OUT --fire --length 0x1004 --count 1 # DANGER: trigger OOB"

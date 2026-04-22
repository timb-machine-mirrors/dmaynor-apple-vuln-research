#!/bin/bash
# Build v047_mte_compare for the current platform.
# Run on each machine separately — produces a native binary.
set -euo pipefail

DIR="$(cd "$(dirname "$0")" && pwd)"
SRC="$DIR/v047_mte_compare.m"
OUT="$DIR/v047_mte_compare"

echo "Building v047_mte_compare..."
clang -framework Foundation -framework IOKit -O2 -fobjc-arc \
      -o "$OUT" "$SRC"
echo "Built: $OUT"
echo ""
echo "Usage:"
echo "  $OUT --check     # safe: open+close, no trigger"
echo "  $OUT             # 10 triggers (conservative)"
echo "  $OUT --full      # 200 triggers (matches Neo lr_hunt run)"

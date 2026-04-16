#!/bin/zsh
set -euo pipefail

SCRIPT_DIR="${0:A:h}"
SRC="$SCRIPT_DIR/usb_name_fuzz.c"
BIN="/tmp/codex-usb-name-fuzz"

if [[ ! -x "$BIN" || "$SRC" -nt "$BIN" ]]; then
  clang -framework IOKit -framework CoreFoundation -O2 -Wall -Wextra -o "$BIN" "$SRC"
fi

exec "$BIN" "$@"

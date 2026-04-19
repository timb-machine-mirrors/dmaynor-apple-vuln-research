#!/bin/bash
# KDP attach to Neo #2 with symbolicated kernelcache
# Run when Neo #2 has panicked (halted by debug=0x144)
set -e

NEO2=192.168.100.20  # Neo #2 via direct Ethernet (en2 on Neo #2 <-> en5 on Neo #1, static)
KC=/Users/dmaynor/code/apple-vuln-research/artifacts/kernelcache-25E253-arm64e.macho

echo "=== KDP attach to Neo #2 (${NEO2}) ==="
echo "Kernelcache: ${KC}"
echo ""
echo "When lldb starts, it will auto-run: kdp-remote ${NEO2}"
echo "Once attached, useful commands:"
echo "  bt all              # backtrace all threads"
echo "  register read       # CPU state at panic"
echo "  image list          # loaded kexts"
echo "  continue            # resume (kernel will reboot via panic)"
echo "  detach              # detach cleanly (kernel stays halted)"
echo ""

exec xcrun lldb \
  -o "target create --arch arm64e '${KC}'" \
  -o "kdp-remote ${NEO2}"

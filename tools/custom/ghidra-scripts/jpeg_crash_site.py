# jpeg_crash_site.py — Ghidra headless script
# Extracts disassembly and decompilation around the V-047 crash site
# in AppleJPEGDriver within the Boot kernelcache.
#
# Crash data from Neo panic log:
#   pc:  0xfffffe003a144c58
#   Kernel text exec base: 0xfffffe003a144000
#   Kernel text exec slide: 0x0000000033140000
#   AppleJPEGDriver in backtrace: 0xfffffe0037fc99b0 -> 0xfffffe0037ff119b
#   KC base: 0xfffffe0035dc8000
#   KC slide: 0x000000002edc4000
#
# Unslid addresses (subtract KC slide 0x2edc4000):
#   AppleJPEGDriver base: 0xfffffe0037fc99b0 - 0x2edc4000 = 0xfffffe00090059b0
#   AppleJPEGDriver end:  0xfffffe0037ff119b - 0x2edc4000 = 0xfffffe000902d19b
#
# From kmutil: AppleJPEGDriver at fileoff 4615824 (0x466E90) in KC
#   vmaddr: 0xfffffe000746ae90
#
# Crash PC (unslid from Air for comparison):
#   Air PC:  0xfffffe00538e8c38
#   Air KC slide: 0x0000000048194000
#   Air unslid PC: 0xfffffe00538e8c38 - 0x48194000 = 0xfffffe000b754c38
#
# Strategy: find the JPEG driver functions in the unslid kernelcache,
# decompile the function containing the crash PC offset, and dump
# cross-references to understand the OOB write path.

from ghidra.program.model.listing import CodeUnit
from ghidra.app.decompiler import DecompInterface
from ghidra.util.task import ConsoleTaskMonitor
import ghidra.program.model.symbol as symbol

import java.io

program = currentProgram
listing = program.getListing()
fm = program.getFunctionManager()
mem = program.getMemory()
monitor = ConsoleTaskMonitor()

OUTPUT_DIR = "/Users/dmaynor/code/apple-vuln-research/artifacts/ghidra-projects/jpeg-re"

# Create output dir
import os
os.makedirs(OUTPUT_DIR, exist_ok=True)

outfile = open(os.path.join(OUTPUT_DIR, "jpeg_crash_analysis.txt"), "w")

def log(msg):
    print(msg)
    outfile.write(msg + "\n")

log("=== AppleJPEGDriver Crash Site Analysis ===")
log("Kernelcache: %s" % program.getExecutablePath())
log("")

# Find all functions - look for JPEG-related symbols
st = program.getSymbolTable()
jpeg_syms = []
si = st.getAllSymbols(True)
while si.hasNext():
    s = si.next()
    name = s.getName()
    if "JPEG" in name or "jpeg" in name or "Jpeg" in name:
        jpeg_syms.append((name, s.getAddress()))

log("JPEG-related symbols found: %d" % len(jpeg_syms))
for name, addr in sorted(jpeg_syms, key=lambda x: str(x[1])):
    log("  0x%s  %s" % (addr, name))
log("")

# The crash PC in the unslid kernelcache
# Neo: kmutil shows AppleJPEGDriver entry at vmaddr 0xfffffe000746ae90
# The driver's __TEXT.__text starts shortly after
# Let's find functions in the JPEG driver address range
jpeg_base = None
jpeg_end = None
for name, addr in jpeg_syms:
    addr_long = addr.getOffset()
    if jpeg_base is None or addr_long < jpeg_base:
        jpeg_base = addr_long
    if jpeg_end is None or addr_long > jpeg_end:
        jpeg_end = addr_long

if jpeg_base and jpeg_end:
    log("JPEG driver range: 0x%x - 0x%x (0x%x bytes)" % (jpeg_base, jpeg_end, jpeg_end - jpeg_base))
    log("")

    # Find all functions in this range
    func = fm.getFunctionAt(toAddr(jpeg_base))
    if func is None:
        func = fm.getFunctionAfter(toAddr(jpeg_base))

    jpeg_funcs = []
    while func is not None and func.getEntryPoint().getOffset() <= jpeg_end + 0x10000:
        jpeg_funcs.append(func)
        func = fm.getFunctionAfter(func.getEntryPoint())

    log("Functions in JPEG driver range: %d" % len(jpeg_funcs))
    for f in jpeg_funcs:
        log("  0x%s  %s (%d bytes)" % (f.getEntryPoint(), f.getName(), f.getBody().getNumAddresses()))
    log("")

    # Set up decompiler
    decomp = DecompInterface()
    decomp.openProgram(program)

    # Decompile each JPEG function
    log("=== DECOMPILATION ===")
    log("")
    for f in jpeg_funcs:
        log("--- Function: %s @ 0x%s ---" % (f.getName(), f.getEntryPoint()))
        result = decomp.decompileFunction(f, 30, monitor)
        if result and result.decompileCompleted():
            c_code = result.getDecompiledFunction().getC()
            log(c_code)
        else:
            log("  [decompilation failed]")
        log("")

    decomp.dispose()
else:
    log("Could not determine JPEG driver address range")
    log("Listing all functions for manual inspection...")
    func_iter = fm.getFunctions(True)
    count = 0
    while func_iter.hasNext() and count < 50:
        f = func_iter.next()
        log("  0x%s  %s" % (f.getEntryPoint(), f.getName()))
        count += 1

outfile.close()
log("Output written to: %s" % OUTPUT_DIR)

// JpegCrashDecomp.java — Decompile functions around the V-047 crash site
// The crash LR (unslid) is 0xfffffe0009210ae0, within __TEXT_EXEC
// base 0xfffffe00092059b0.
//
// @category Analysis

import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.program.model.listing.*;
import ghidra.program.model.address.*;
import java.io.*;
import java.util.*;

public class JpegCrashDecomp extends GhidraScript {

    @Override
    public void run() throws Exception {
        String outDir = "/Users/dmaynor/code/apple-vuln-research/artifacts/ghidra-projects/jpeg-re";
        new File(outDir).mkdirs();

        PrintWriter out = new PrintWriter(new FileWriter(outDir + "/jpeg_all_functions.txt"));
        PrintWriter decomp_out = new PrintWriter(new FileWriter(outDir + "/jpeg_decompiled.c"));

        FunctionManager fm = currentProgram.getFunctionManager();
        DecompInterface decomp = new DecompInterface();
        decomp.openProgram(currentProgram);

        // The crash addresses (unslid):
        // Neo crash LR in JPEG: 0xfffffe0009210ae0
        // Neo crash PC: 0xfffffe0009200c58 (in kernel text exec, not JPEG — this is the fault handler)
        // The actual JPEG function that was executing when it faulted:
        // backtrace shows lr: 0xfffffe0037fd4ae0 → unslid: 0xfffffe0009210ae0
        //
        // TEXT_EXEC base: 0xfffffe00092059b0
        // TEXT_EXEC size: 161772 (0x277EC)
        // TEXT_EXEC end:  0xfffffe000922d19c

        long textExecBase = 0xfffffe00092059b0L;
        long textExecEnd = textExecBase + 161772;
        long crashLR = 0xfffffe0009210ae0L;

        out.println("=== AppleJPEGDriver Function Listing ===");
        out.println(String.format("TEXT_EXEC: 0x%x - 0x%x (%d bytes)", textExecBase, textExecEnd, 161772));
        out.println(String.format("Crash LR (unslid): 0x%x", crashLR));
        out.println(String.format("Crash LR offset from base: 0x%x", crashLR - textExecBase));
        out.println("");

        decomp_out.println("// AppleJPEGDriver decompiled — V-047 crash site analysis");
        decomp_out.println(String.format("// TEXT_EXEC base: 0x%x", textExecBase));
        decomp_out.println(String.format("// Crash LR: 0x%x (offset 0x%x)", crashLR, crashLR - textExecBase));
        decomp_out.println("");

        // List and decompile ALL functions
        FunctionIterator fi = fm.getFunctions(true);
        int funcCount = 0;
        Function crashFunc = null;

        List<Function> allFuncs = new ArrayList<>();
        while (fi.hasNext()) {
            Function f = fi.next();
            allFuncs.add(f);
            long entry = f.getEntryPoint().getOffset();
            long bodyEnd = entry + f.getBody().getNumAddresses();

            String marker = "";
            if (crashLR >= entry && crashLR < bodyEnd) {
                marker = " *** CRASH SITE ***";
                crashFunc = f;
            }

            out.println(String.format("  [%3d] 0x%s  %s (%d bytes)%s",
                funcCount, f.getEntryPoint(), f.getName(),
                f.getBody().getNumAddresses(), marker));
            funcCount++;
        }
        out.println("");
        out.println("Total functions: " + funcCount);
        out.println("");

        if (crashFunc != null) {
            out.println("=== CRASH FUNCTION ===");
            out.println(String.format("Function: %s @ 0x%s", crashFunc.getName(), crashFunc.getEntryPoint()));
            out.println(String.format("Size: %d bytes", crashFunc.getBody().getNumAddresses()));
            out.println(String.format("Crash LR offset within function: 0x%x",
                crashLR - crashFunc.getEntryPoint().getOffset()));
            out.println("");
        }

        // Decompile all functions, marking the crash one
        println("Decompiling " + allFuncs.size() + " functions...");
        for (Function f : allFuncs) {
            if (monitor.isCancelled()) break;

            long entry = f.getEntryPoint().getOffset();
            long bodyEnd = entry + f.getBody().getNumAddresses();
            boolean isCrash = (crashLR >= entry && crashLR < bodyEnd);

            String header = String.format("// === %s @ 0x%s (%d bytes)%s ===",
                f.getName(), f.getEntryPoint(), f.getBody().getNumAddresses(),
                isCrash ? " *** CRASH SITE ***" : "");

            decomp_out.println(header);

            DecompileResults result = decomp.decompileFunction(f, 120, monitor);
            if (result != null && result.decompileCompleted()) {
                String c = result.getDecompiledFunction().getC();
                decomp_out.println(c);

                // Also write crash function to separate file
                if (isCrash) {
                    PrintWriter crash_out = new PrintWriter(
                        new FileWriter(outDir + "/crash_function.c"));
                    crash_out.println(header);
                    crash_out.println(c);
                    crash_out.close();

                    out.println("=== CRASH FUNCTION DECOMPILATION ===");
                    out.println(c);
                }
            } else {
                decomp_out.println("// [decompilation failed]");
            }
            decomp_out.println("");
        }

        decomp.dispose();
        out.close();
        decomp_out.close();

        println("Output written to: " + outDir);
        println("Total functions decompiled: " + allFuncs.size());
        if (crashFunc != null) {
            println("Crash function: " + crashFunc.getName() + " @ " + crashFunc.getEntryPoint());
        }
    }
}

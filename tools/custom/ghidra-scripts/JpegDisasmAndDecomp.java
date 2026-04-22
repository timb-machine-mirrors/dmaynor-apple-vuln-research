// JpegDisasmAndDecomp.java — Force disassembly of raw binary then decompile
// @category Analysis

import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.program.model.listing.*;
import ghidra.program.model.address.*;
import ghidra.program.model.mem.*;
import java.io.*;
import java.util.*;

public class JpegDisasmAndDecomp extends GhidraScript {

    @Override
    public void run() throws Exception {
        String outDir = "/Users/dmaynor/code/apple-vuln-research/artifacts/ghidra-projects/jpeg-re";
        new File(outDir).mkdirs();

        Memory mem = currentProgram.getMemory();
        AddressFactory af = currentProgram.getAddressFactory();
        FunctionManager fm = currentProgram.getFunctionManager();

        // Get the memory block
        MemoryBlock[] blocks = mem.getBlocks();
        println("Memory blocks: " + blocks.length);
        for (MemoryBlock b : blocks) {
            println(String.format("  %s: 0x%s - 0x%s (%d bytes)",
                b.getName(), b.getStart(), b.getEnd(), b.getSize()));
        }

        if (blocks.length == 0) {
            println("No memory blocks found!");
            return;
        }

        Address start = blocks[0].getStart();
        Address end = blocks[0].getEnd();
        long size = blocks[0].getSize();

        println(String.format("Disassembling from 0x%s to 0x%s (%d bytes)...", start, end, size));

        // Force disassembly of the entire block
        DisassembleCommand cmd = new DisassembleCommand(start, null, true);
        cmd.applyTo(currentProgram, monitor);
        println("Disassembly complete. Errors: " + cmd.getStatusMsg());

        // Now create functions at likely entry points
        // ARM64: look for STP x29, x30 (frame setup) pattern
        println("Searching for function prologues...");
        int funcCount = 0;
        Address addr = start;
        while (addr != null && addr.compareTo(end) <= 0) {
            Instruction instr = currentProgram.getListing().getInstructionAt(addr);
            if (instr != null) {
                String mnemonic = instr.getMnemonicString();
                // STP with x29/x30 is typical function prologue
                if (mnemonic.equals("stp") && instr.toString().contains("x29")) {
                    // Check if there's already a function here
                    Function existing = fm.getFunctionContaining(addr);
                    if (existing == null) {
                        CreateFunctionCmd fcmd = new CreateFunctionCmd(addr);
                        fcmd.applyTo(currentProgram, monitor);
                        funcCount++;
                    }
                }
                addr = instr.getMaxAddress().next();
            } else {
                addr = addr.add(4); // skip unrecognized, try next 4-byte aligned
            }
        }
        println("Created " + funcCount + " functions from prologues");

        // Also create function at the crash LR address
        long crashLR = 0xfffffe0009210ae0L;
        Address crashAddr = toAddr(crashLR);
        Function crashFunc = fm.getFunctionContaining(crashAddr);
        if (crashFunc != null) {
            println("Crash LR is within function: " + crashFunc.getName() + " @ " + crashFunc.getEntryPoint());
        } else {
            println("Crash LR not within any function. Creating one nearby...");
            // Walk backward to find function start
            Address search = crashAddr;
            for (int i = 0; i < 500; i++) {
                search = search.subtract(4);
                Instruction instr = currentProgram.getListing().getInstructionAt(search);
                if (instr != null && instr.getMnemonicString().equals("stp")
                    && instr.toString().contains("x29")) {
                    CreateFunctionCmd fcmd = new CreateFunctionCmd(search);
                    fcmd.applyTo(currentProgram, monitor);
                    crashFunc = fm.getFunctionAt(search);
                    println("Created crash function at: " + search);
                    break;
                }
            }
        }

        // Count total functions
        FunctionIterator fi = fm.getFunctions(true);
        List<Function> allFuncs = new ArrayList<>();
        while (fi.hasNext()) allFuncs.add(fi.next());
        println("Total functions: " + allFuncs.size());

        // Decompile all functions
        PrintWriter listing = new PrintWriter(new FileWriter(outDir + "/jpeg_all_functions.txt"));
        PrintWriter decompFile = new PrintWriter(new FileWriter(outDir + "/jpeg_decompiled.c"));

        listing.println("=== AppleJPEGDriver Functions ===");
        listing.println("Total: " + allFuncs.size());
        listing.println(String.format("Crash LR: 0x%x", crashLR));
        listing.println("");

        decompFile.println("// AppleJPEGDriver decompiled — all functions");
        decompFile.println(String.format("// Crash LR: 0x%x", crashLR));
        decompFile.println("");

        DecompInterface decomp = new DecompInterface();
        decomp.openProgram(currentProgram);

        for (int i = 0; i < allFuncs.size(); i++) {
            if (monitor.isCancelled()) break;
            Function f = allFuncs.get(i);

            long entry = f.getEntryPoint().getOffset();
            long bodyEnd = entry + f.getBody().getNumAddresses();
            boolean isCrash = (crashLR >= entry && crashLR < bodyEnd);

            String marker = isCrash ? " *** CRASH ***" : "";
            listing.println(String.format("[%3d] 0x%s  %s (%d bytes)%s",
                i, f.getEntryPoint(), f.getName(), f.getBody().getNumAddresses(), marker));

            String header = String.format("// [%d] %s @ 0x%s%s",
                i, f.getName(), f.getEntryPoint(), marker);
            decompFile.println(header);

            DecompileResults result = decomp.decompileFunction(f, 120, monitor);
            if (result != null && result.decompileCompleted()) {
                String c = result.getDecompiledFunction().getC();
                decompFile.println(c);

                if (isCrash) {
                    PrintWriter crashFile = new PrintWriter(new FileWriter(outDir + "/crash_function.c"));
                    crashFile.println("// CRASH FUNCTION — V-047 OOB write site");
                    crashFile.println(String.format("// Entry: 0x%s", f.getEntryPoint()));
                    crashFile.println(String.format("// Crash LR offset: 0x%x", crashLR - entry));
                    crashFile.println("");
                    crashFile.println(c);
                    crashFile.close();
                    println("*** Crash function decompiled: " + f.getName());
                }
            } else {
                decompFile.println("// [decompilation failed]");
            }
            decompFile.println("");
        }

        decomp.dispose();
        listing.close();
        decompFile.close();

        println("Done. Output in: " + outDir);
    }
}

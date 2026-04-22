// JpegForceAnalysis.java — Force function creation and decompilation
// ARM64e kernel code uses PACIBSP prologues, not plain STP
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

public class JpegForceAnalysis extends GhidraScript {

    @Override
    public void run() throws Exception {
        String outDir = "/Users/dmaynor/code/apple-vuln-research/artifacts/ghidra-projects/jpeg-re";
        new File(outDir).mkdirs();

        Memory mem = currentProgram.getMemory();
        FunctionManager fm = currentProgram.getFunctionManager();
        Listing listing = currentProgram.getListing();

        MemoryBlock block = mem.getBlocks()[0];
        Address start = block.getStart();
        Address end = block.getEnd();

        println(String.format("Block: 0x%s - 0x%s (%d bytes)", start, end, block.getSize()));

        // Step 1: Disassemble everything
        DisassembleCommand cmd = new DisassembleCommand(start, null, true);
        cmd.applyTo(currentProgram, monitor);

        // Count instructions
        int instrCount = 0;
        InstructionIterator ii = listing.getInstructions(start, true);
        while (ii.hasNext()) { ii.next(); instrCount++; }
        println("Instructions after disassembly: " + instrCount);

        // Step 2: Find function prologues
        // ARM64e patterns:
        // PACIBSP (0xD503237F) followed by STP
        // Or just STP x29, x30, [sp, #-X]! (sign-extended frame setup)
        // Or SUB sp, sp, #X followed by STP
        int funcCount = 0;
        Address addr = start;

        // Read raw bytes to find PACIBSP (d5 03 23 7f in little-endian = 7f 23 03 d5)
        while (addr != null && addr.compareTo(end) <= 0) {
            try {
                int word = mem.getInt(addr);
                // PACIBSP = 0xD503237F
                if (word == 0xD503237F) {
                    Function existing = fm.getFunctionContaining(addr);
                    if (existing == null) {
                        CreateFunctionCmd fcmd = new CreateFunctionCmd(addr);
                        if (fcmd.applyTo(currentProgram, monitor)) {
                            funcCount++;
                        }
                    }
                }
                addr = addr.add(4);
            } catch (Exception e) {
                addr = addr.add(4);
            }
        }
        println("Functions from PACIBSP: " + funcCount);

        // Also look for SUB sp, sp patterns (non-PAC functions)
        addr = start;
        while (addr != null && addr.compareTo(end) <= 0) {
            try {
                Instruction instr = listing.getInstructionAt(addr);
                if (instr != null) {
                    String mn = instr.getMnemonicString();
                    String rep = instr.toString();
                    if ((mn.equals("sub") || mn.equals("stp")) && rep.contains("sp")) {
                        // Check if this looks like a function start (preceded by RET or no instruction)
                        Address prev = addr.subtract(4);
                        Instruction prevInstr = listing.getInstructionAt(prev);
                        if (prevInstr == null || prevInstr.getMnemonicString().equals("ret")
                            || prevInstr.getMnemonicString().equals("b")) {
                            Function existing = fm.getFunctionContaining(addr);
                            if (existing == null) {
                                CreateFunctionCmd fcmd = new CreateFunctionCmd(addr);
                                if (fcmd.applyTo(currentProgram, monitor)) {
                                    funcCount++;
                                }
                            }
                        }
                    }
                    addr = instr.getMaxAddress().next();
                } else {
                    addr = addr.add(4);
                }
            } catch (Exception e) {
                addr = addr.add(4);
            }
        }
        println("Total functions after prologue search: " + funcCount);

        // Recount
        FunctionIterator fi = fm.getFunctions(true);
        List<Function> allFuncs = new ArrayList<>();
        while (fi.hasNext()) allFuncs.add(fi.next());
        println("Final function count: " + allFuncs.size());

        // Crash LR
        long crashLR = 0xfffffe0009210ae0L;
        Function crashFunc = fm.getFunctionContaining(toAddr(crashLR));
        if (crashFunc != null) {
            println("*** Crash LR in function: " + crashFunc.getName() + " @ " + crashFunc.getEntryPoint());
        } else {
            println("Crash LR not in any function — dumping raw disassembly around it");
            // Dump 100 instructions around crash LR
            PrintWriter rawDump = new PrintWriter(new FileWriter(outDir + "/crash_site_raw.txt"));
            rawDump.println("=== Raw disassembly around crash LR 0x" + Long.toHexString(crashLR) + " ===");
            Address crashAddr = toAddr(crashLR);
            Address dumpStart = crashAddr.subtract(200);
            Instruction instr = listing.getInstructionAfter(dumpStart);
            int count = 0;
            while (instr != null && count < 100) {
                String marker = (instr.getAddress().getOffset() == crashLR) ? " <<< CRASH LR" : "";
                rawDump.println(String.format("  0x%s: %s%s", instr.getAddress(), instr, marker));
                instr = listing.getInstructionAfter(instr.getMaxAddress());
                count++;
            }
            rawDump.close();
        }

        // Decompile all functions
        PrintWriter funcList = new PrintWriter(new FileWriter(outDir + "/jpeg_all_functions.txt"));
        PrintWriter decompFile = new PrintWriter(new FileWriter(outDir + "/jpeg_decompiled.c"));

        funcList.println("=== AppleJPEGDriver Functions ===");
        funcList.println("Total: " + allFuncs.size());
        funcList.println(String.format("Crash LR: 0x%x", crashLR));
        funcList.println("");

        decompFile.println("// AppleJPEGDriver full decompilation");
        decompFile.println(String.format("// %d functions, crash LR at 0x%x", allFuncs.size(), crashLR));
        decompFile.println("");

        DecompInterface decomp = new DecompInterface();
        decomp.openProgram(currentProgram);

        for (int i = 0; i < allFuncs.size(); i++) {
            if (monitor.isCancelled()) break;
            Function f = allFuncs.get(i);
            long entry = f.getEntryPoint().getOffset();
            long bodySize = f.getBody().getNumAddresses();
            boolean isCrash = (crashLR >= entry && crashLR < entry + bodySize);

            String marker = isCrash ? " *** CRASH ***" : "";
            funcList.println(String.format("[%3d] 0x%s  %s (%d bytes)%s",
                i, f.getEntryPoint(), f.getName(), bodySize, marker));

            decompFile.println(String.format("// [%d] %s @ 0x%s (%d bytes)%s",
                i, f.getName(), f.getEntryPoint(), bodySize, marker));

            DecompileResults result = decomp.decompileFunction(f, 120, monitor);
            if (result != null && result.decompileCompleted()) {
                String c = result.getDecompiledFunction().getC();
                decompFile.println(c);
                if (isCrash) {
                    PrintWriter cf = new PrintWriter(new FileWriter(outDir + "/crash_function.c"));
                    cf.println("// CRASH FUNCTION");
                    cf.println(String.format("// Entry: 0x%s, crash LR offset: +0x%x", f.getEntryPoint(), crashLR - entry));
                    cf.println(c);
                    cf.close();
                    println("*** Crash function decompiled to crash_function.c");
                }
            } else {
                decompFile.println("// [decompilation failed]");
            }
            decompFile.println("");
        }

        decomp.dispose();
        funcList.close();
        decompFile.close();

        println("Done. Output: " + outDir);
    }
}

// JpegFindAndDecomp.java — Find JPEG driver in fileset KC and decompile
// Handles multi-block fileset kernelcache where the JPEG driver
// is in a different memory region than the KC entry point.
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

public class JpegFindAndDecomp extends GhidraScript {

    static final String OUT_DIR = "/Users/dmaynor/code/apple-vuln-research/artifacts/ghidra-projects/jpeg-re";

    // Known JPEG driver addresses (unslid, from kmutil)
    static final long JPEG_TEXT_EXEC_START = 0xfffffe00092059b0L;
    static final long JPEG_TEXT_EXEC_SIZE = 161772;
    static final long JPEG_TEXT_EXEC_END = JPEG_TEXT_EXEC_START + JPEG_TEXT_EXEC_SIZE;

    // Crash LR (unslid from Neo panic)
    static final long CRASH_LR = 0xfffffe0009210ae0L;

    @Override
    public void run() throws Exception {
        new File(OUT_DIR).mkdirs();
        PrintWriter log = new PrintWriter(new FileWriter(OUT_DIR + "/find_and_decomp.log"));

        Memory mem = currentProgram.getMemory();
        FunctionManager fm = currentProgram.getFunctionManager();
        Listing listing = currentProgram.getListing();

        // Step 1: Enumerate all memory blocks, find the one containing JPEG
        MemoryBlock[] blocks = mem.getBlocks();
        log.println("=== Memory Blocks ===");
        log.println("Total blocks: " + blocks.length);

        MemoryBlock jpegBlock = null;
        for (MemoryBlock b : blocks) {
            long bStart = b.getStart().getOffset();
            long bEnd = b.getEnd().getOffset();
            long bSize = b.getSize();
            String marker = "";
            if (JPEG_TEXT_EXEC_START >= bStart && JPEG_TEXT_EXEC_START <= bEnd) {
                marker = " *** CONTAINS JPEG ***";
                jpegBlock = b;
            }
            if (CRASH_LR >= bStart && CRASH_LR <= bEnd) {
                marker += " *** CONTAINS CRASH LR ***";
            }
            log.println(String.format("  %s: 0x%x - 0x%x (%d bytes / %.1f MB)%s",
                b.getName(), bStart, bEnd, bSize, bSize / 1048576.0, marker));
        }
        log.println("");

        if (jpegBlock == null) {
            println("JPEG driver block not found! Searching by address range...");
            log.println("ERROR: No block contains JPEG TEXT_EXEC at 0x" + Long.toHexString(JPEG_TEXT_EXEC_START));

            // Try to find any block in the fffffe range
            for (MemoryBlock b : blocks) {
                long bStart = b.getStart().getOffset();
                if ((bStart & 0xFFFFFF0000000000L) == 0xFFFFFE0000000000L) {
                    log.println("  Candidate arm64e block: " + b.getName() +
                        " at 0x" + Long.toHexString(bStart));
                    jpegBlock = b; // take last one in arm64e range
                }
            }
            log.println("");
        }

        if (jpegBlock == null) {
            println("No arm64e blocks found. Cannot proceed.");
            log.close();
            return;
        }

        println("JPEG block: " + jpegBlock.getName() + " at " + jpegBlock.getStart());
        log.println("Using block: " + jpegBlock.getName());
        log.println("");

        // Step 2: Disassemble the JPEG region
        Address jpegStart = toAddr(JPEG_TEXT_EXEC_START);
        Address jpegEnd = toAddr(JPEG_TEXT_EXEC_END);
        Address crashAddr = toAddr(CRASH_LR);

        println("Disassembling JPEG TEXT_EXEC region...");
        DisassembleCommand cmd = new DisassembleCommand(jpegStart, null, true);
        cmd.applyTo(currentProgram, monitor);

        // Count instructions in JPEG range
        int instrCount = 0;
        InstructionIterator ii = listing.getInstructions(jpegStart, true);
        while (ii.hasNext()) {
            Instruction instr = ii.next();
            if (instr.getAddress().getOffset() > JPEG_TEXT_EXEC_END) break;
            instrCount++;
        }
        println("Instructions in JPEG range: " + instrCount);
        log.println("Instructions disassembled: " + instrCount);

        // Step 3: Create functions at PACIBSP prologues in JPEG range
        int funcCount = 0;
        Address addr = jpegStart;
        while (addr != null && addr.getOffset() < JPEG_TEXT_EXEC_END) {
            try {
                int word = mem.getInt(addr);
                if (word == 0xD503237F) { // PACIBSP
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
        log.println("Functions from PACIBSP: " + funcCount);

        // Also try: look for function starts after RET instructions
        addr = jpegStart;
        while (addr != null && addr.getOffset() < JPEG_TEXT_EXEC_END) {
            try {
                Instruction instr = listing.getInstructionAt(addr);
                if (instr != null) {
                    if (instr.getMnemonicString().equals("ret") ||
                        instr.getMnemonicString().equals("retab") ||
                        instr.getMnemonicString().equals("retaa")) {
                        Address next = instr.getMaxAddress().next();
                        if (next != null && next.getOffset() < JPEG_TEXT_EXEC_END) {
                            Instruction nextInstr = listing.getInstructionAt(next);
                            if (nextInstr != null) {
                                Function existing = fm.getFunctionContaining(next);
                                if (existing == null) {
                                    CreateFunctionCmd fcmd = new CreateFunctionCmd(next);
                                    if (fcmd.applyTo(currentProgram, monitor)) {
                                        funcCount++;
                                    }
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
        println("Total functions after all heuristics: " + funcCount);
        log.println("Total functions after RET heuristic: " + funcCount);

        // Collect all functions in JPEG range
        FunctionIterator fi = fm.getFunctions(jpegStart, true);
        List<Function> jpegFuncs = new ArrayList<>();
        while (fi.hasNext()) {
            Function f = fi.next();
            if (f.getEntryPoint().getOffset() > JPEG_TEXT_EXEC_END) break;
            jpegFuncs.add(f);
        }
        println("Functions in JPEG range: " + jpegFuncs.size());

        // Step 4: Find crash function
        Function crashFunc = fm.getFunctionContaining(crashAddr);
        if (crashFunc != null) {
            println("*** Crash LR in: " + crashFunc.getName() + " @ " + crashFunc.getEntryPoint());
            log.println("Crash function: " + crashFunc.getName() + " @ " + crashFunc.getEntryPoint());
        } else {
            log.println("Crash LR not in any function");
        }

        // Step 5: Dump raw disassembly around crash site regardless
        PrintWriter rawDump = new PrintWriter(new FileWriter(OUT_DIR + "/crash_site_disasm.txt"));
        rawDump.println("=== Disassembly around crash LR 0x" + Long.toHexString(CRASH_LR) + " ===");
        rawDump.println("");

        Address dumpStart = crashAddr.subtract(400);
        if (dumpStart.getOffset() < JPEG_TEXT_EXEC_START)
            dumpStart = toAddr(JPEG_TEXT_EXEC_START);

        Instruction instr = listing.getInstructionAt(dumpStart);
        if (instr == null) instr = listing.getInstructionAfter(dumpStart);
        int count = 0;
        while (instr != null && count < 200) {
            String marker = "";
            if (instr.getAddress().getOffset() == CRASH_LR) marker = "  <<< CRASH LR";
            rawDump.println(String.format("0x%s: %-40s%s",
                instr.getAddress(), instr.toString(), marker));
            instr = listing.getInstructionAfter(instr.getMaxAddress());
            count++;
        }
        rawDump.close();

        // Step 6: Decompile all JPEG functions
        PrintWriter funcList = new PrintWriter(new FileWriter(OUT_DIR + "/jpeg_all_functions.txt"));
        PrintWriter decompFile = new PrintWriter(new FileWriter(OUT_DIR + "/jpeg_decompiled.c"));

        funcList.println("=== AppleJPEGDriver Functions ===");
        funcList.println("Total: " + jpegFuncs.size());
        funcList.println(String.format("TEXT_EXEC: 0x%x - 0x%x", JPEG_TEXT_EXEC_START, JPEG_TEXT_EXEC_END));
        funcList.println(String.format("Crash LR: 0x%x", CRASH_LR));
        funcList.println("");

        decompFile.println("// AppleJPEGDriver decompilation — " + jpegFuncs.size() + " functions");
        decompFile.println(String.format("// Crash LR: 0x%x", CRASH_LR));
        decompFile.println("");

        DecompInterface decomp = new DecompInterface();
        decomp.openProgram(currentProgram);

        for (int i = 0; i < jpegFuncs.size(); i++) {
            if (monitor.isCancelled()) break;
            Function f = jpegFuncs.get(i);
            long entry = f.getEntryPoint().getOffset();
            long bodySize = f.getBody().getNumAddresses();
            boolean isCrash = (CRASH_LR >= entry && CRASH_LR < entry + bodySize);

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
                    PrintWriter cf = new PrintWriter(new FileWriter(OUT_DIR + "/crash_function.c"));
                    cf.println("// V-047 CRASH FUNCTION — AppleJPEGDriver OOB write site");
                    cf.println(String.format("// Entry: 0x%s", f.getEntryPoint()));
                    cf.println(String.format("// Crash LR: 0x%x (offset +0x%x from entry)",
                        CRASH_LR, CRASH_LR - entry));
                    cf.println("");
                    cf.println(c);
                    cf.close();
                    println("*** Crash function saved to crash_function.c");
                }
            } else {
                decompFile.println("// [decompilation failed]");
            }
            decompFile.println("");
        }

        decomp.dispose();
        funcList.close();
        decompFile.close();
        log.close();

        println("Done. Output: " + OUT_DIR);
    }
}

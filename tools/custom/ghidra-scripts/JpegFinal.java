// JpegFinal.java — Decompile AppleJPEGDriver at corrected Ghidra addresses
// The KC fileset maps vmaddrs to a different base in Ghidra.
// JPEG TEXT_EXEC vmaddr 0xfffffe00092059b0 → Ghidra 0xffffff80023059b0
// Crash LR 0xfffffe0009210ae0 → Ghidra 0xffffff8002310ae0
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

public class JpegFinal extends GhidraScript {

    static final String OUT = "/Users/dmaynor/code/apple-vuln-research/artifacts/ghidra-projects/jpeg-re";

    // Ghidra-mapped addresses
    static final long JPEG_START = 0xffffff80023059b0L;
    static final long JPEG_SIZE = 161772;
    static final long JPEG_END = JPEG_START + JPEG_SIZE;
    static final long CRASH_LR = 0xffffff8002310ae0L;

    @Override
    public void run() throws Exception {
        new File(OUT).mkdirs();
        PrintWriter log = new PrintWriter(new FileWriter(OUT + "/jpeg_final.log"));

        FunctionManager fm = currentProgram.getFunctionManager();
        Listing listing = currentProgram.getListing();
        Memory mem = currentProgram.getMemory();

        Address jpegStart = toAddr(JPEG_START);
        Address jpegEnd = toAddr(JPEG_END);
        Address crashAddr = toAddr(CRASH_LR);

        log.println(String.format("JPEG range: 0x%x - 0x%x (%d bytes)", JPEG_START, JPEG_END, JPEG_SIZE));
        log.println(String.format("Crash LR: 0x%x (offset +0x%x)", CRASH_LR, CRASH_LR - JPEG_START));

        // Check if this region is already disassembled
        Instruction firstInstr = listing.getInstructionAt(jpegStart);
        if (firstInstr == null) {
            println("Disassembling JPEG region...");
            DisassembleCommand cmd = new DisassembleCommand(jpegStart, null, true);
            cmd.applyTo(currentProgram, monitor);
        }

        // Count instructions
        int instrCount = 0;
        InstructionIterator ii = listing.getInstructions(jpegStart, true);
        while (ii.hasNext()) {
            Instruction i = ii.next();
            if (i.getAddress().getOffset() > JPEG_END) break;
            instrCount++;
        }
        println("Instructions in JPEG range: " + instrCount);
        log.println("Instructions: " + instrCount);

        // Create functions at PACIBSP and after RET
        int created = 0;
        Address addr = jpegStart;
        while (addr != null && addr.getOffset() < JPEG_END) {
            try {
                int word = mem.getInt(addr);
                if (word == 0xD503237F) { // PACIBSP
                    if (fm.getFunctionContaining(addr) == null) {
                        CreateFunctionCmd c = new CreateFunctionCmd(addr);
                        if (c.applyTo(currentProgram, monitor)) created++;
                    }
                }
                addr = addr.add(4);
            } catch (Exception e) { addr = addr.add(4); }
        }

        // After RET
        addr = jpegStart;
        while (addr != null && addr.getOffset() < JPEG_END) {
            try {
                Instruction instr = listing.getInstructionAt(addr);
                if (instr != null) {
                    String mn = instr.getMnemonicString();
                    if (mn.equals("ret") || mn.equals("retab") || mn.equals("retaa")) {
                        Address next = instr.getMaxAddress().next();
                        if (next != null && next.getOffset() < JPEG_END) {
                            if (fm.getFunctionContaining(next) == null) {
                                CreateFunctionCmd c = new CreateFunctionCmd(next);
                                if (c.applyTo(currentProgram, monitor)) created++;
                            }
                        }
                    }
                    addr = instr.getMaxAddress().next();
                } else {
                    addr = addr.add(4);
                }
            } catch (Exception e) { addr = addr.add(4); }
        }

        println("Created " + created + " functions");
        log.println("Functions created: " + created);

        // Collect functions
        FunctionIterator fi = fm.getFunctions(jpegStart, true);
        List<Function> funcs = new ArrayList<>();
        while (fi.hasNext()) {
            Function f = fi.next();
            if (f.getEntryPoint().getOffset() > JPEG_END) break;
            funcs.add(f);
        }
        println("Functions in JPEG range: " + funcs.size());
        log.println("Total functions: " + funcs.size());

        // Find crash function
        Function crashFunc = fm.getFunctionContaining(crashAddr);
        if (crashFunc != null) {
            println("*** Crash function: " + crashFunc.getName() + " @ " + crashFunc.getEntryPoint());
            log.println("Crash function: " + crashFunc.getName() + " @ " + crashFunc.getEntryPoint());
        } else {
            log.println("Crash LR not in recognized function");
        }

        // Dump disassembly around crash site
        PrintWriter disasm = new PrintWriter(new FileWriter(OUT + "/crash_site_disasm.txt"));
        disasm.println(String.format("=== Disassembly around crash LR 0x%x ===", CRASH_LR));
        disasm.println(String.format("=== (JPEG driver offset +0x%x) ===", CRASH_LR - JPEG_START));
        disasm.println("");
        Address dumpStart = crashAddr.subtract(200);
        Instruction instr = listing.getInstructionAt(dumpStart);
        if (instr == null) instr = listing.getInstructionAfter(dumpStart);
        int count = 0;
        while (instr != null && count < 150) {
            String marker = (instr.getAddress().getOffset() == CRASH_LR) ? "  <<< CRASH LR" : "";
            disasm.println(String.format("0x%s: %-45s%s", instr.getAddress(), instr, marker));
            instr = listing.getInstructionAfter(instr.getMaxAddress());
            count++;
        }
        disasm.close();

        // Decompile
        PrintWriter funcList = new PrintWriter(new FileWriter(OUT + "/jpeg_all_functions.txt"));
        PrintWriter decompFile = new PrintWriter(new FileWriter(OUT + "/jpeg_decompiled.c"));

        funcList.println(String.format("=== AppleJPEGDriver: %d functions ===", funcs.size()));
        funcList.println(String.format("Crash LR: 0x%x (Ghidra) / 0x%x (vmaddr)", CRASH_LR, 0xfffffe0009210ae0L));
        funcList.println("");

        decompFile.println("// AppleJPEGDriver full decompilation");
        decompFile.println(String.format("// %d functions", funcs.size()));
        decompFile.println("");

        DecompInterface decomp = new DecompInterface();
        decomp.openProgram(currentProgram);

        for (int i = 0; i < funcs.size(); i++) {
            if (monitor.isCancelled()) break;
            Function f = funcs.get(i);
            long entry = f.getEntryPoint().getOffset();
            long sz = f.getBody().getNumAddresses();
            boolean isCrash = (CRASH_LR >= entry && CRASH_LR < entry + sz);
            String marker = isCrash ? " *** CRASH ***" : "";

            funcList.println(String.format("[%3d] 0x%s  %s (%d bytes)%s", i, f.getEntryPoint(), f.getName(), sz, marker));
            decompFile.println(String.format("// [%d] %s @ 0x%s%s", i, f.getName(), f.getEntryPoint(), marker));

            DecompileResults result = decomp.decompileFunction(f, 120, monitor);
            if (result != null && result.decompileCompleted()) {
                String c = result.getDecompiledFunction().getC();
                decompFile.println(c);
                if (isCrash) {
                    PrintWriter cf = new PrintWriter(new FileWriter(OUT + "/crash_function.c"));
                    cf.println("// V-047 CRASH FUNCTION");
                    cf.println(String.format("// Ghidra entry: 0x%s", f.getEntryPoint()));
                    cf.println(String.format("// Real vmaddr: 0x%x", 0xfffffe00092059b0L + (entry - JPEG_START)));
                    cf.println(String.format("// Crash LR offset: +0x%x", CRASH_LR - entry));
                    cf.println(""); cf.println(c); cf.close();
                    println("*** Crash function saved: " + f.getName());
                }
            } else {
                decompFile.println("// [decompile failed]");
            }
            decompFile.println("");
        }

        decomp.dispose();
        funcList.close();
        decompFile.close();
        log.close();
        println("Done. Output: " + OUT);
    }
}

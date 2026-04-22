// Ghidra headless script: Decompile AppleNVMeEANUC functions
// Focus: externalMethod, dispatch table, entitlement checks, selector handlers
//@category Analysis

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.symbol.Symbol;
import ghidra.program.model.symbol.SymbolIterator;
import ghidra.program.model.symbol.SymbolTable;
import ghidra.program.model.address.Address;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.data.*;
import ghidra.program.model.listing.Data;

import java.io.File;
import java.io.PrintWriter;
import java.util.ArrayList;
import java.util.List;

public class DecompileEANUC extends GhidraScript {

    @Override
    public void run() throws Exception {
        String outputDir = getScriptArgs()[0];
        File outFile = new File(outputDir, "eanuc_decompilation.txt");
        PrintWriter pw = new PrintWriter(outFile);

        DecompInterface decomp = new DecompInterface();
        decomp.openProgram(currentProgram);

        pw.println("=== AppleNVMeEANUC Reverse Engineering Report ===");
        pw.println("Binary: " + currentProgram.getExecutablePath());
        pw.println("Date: " + new java.util.Date());
        pw.println();

        // 1. Decompile all EANUC functions
        pw.println("========================================");
        pw.println("SECTION 1: All AppleNVMeEANUC Functions");
        pw.println("========================================");
        pw.println();

        FunctionIterator funcIter = currentProgram.getFunctionManager().getFunctions(true);
        List<Function> eanucFuncs = new ArrayList<>();
        List<Function> eanFuncs = new ArrayList<>();
        List<Function> allFuncs = new ArrayList<>();

        while (funcIter.hasNext()) {
            Function f = funcIter.next();
            String name = f.getName(true);
            allFuncs.add(f);
            if (name.contains("AppleNVMeEANUC")) {
                eanucFuncs.add(f);
            }
            if (name.contains("AppleNVMeEAN") && !name.contains("EANUC")) {
                eanFuncs.add(f);
            }
        }

        pw.println("Found " + eanucFuncs.size() + " AppleNVMeEANUC functions:");
        for (Function f : eanucFuncs) {
            pw.println("  " + f.getName(true) + " @ " + f.getEntryPoint());
        }
        pw.println();
        pw.println("Found " + eanFuncs.size() + " AppleNVMeEAN functions:");
        for (Function f : eanFuncs) {
            pw.println("  " + f.getName(true) + " @ " + f.getEntryPoint());
        }
        pw.println();

        // Decompile each EANUC function
        for (Function f : eanucFuncs) {
            pw.println("--- " + f.getName(true) + " @ " + f.getEntryPoint() + " ---");
            DecompileResults res = decomp.decompileFunction(f, 60, monitor);
            if (res.decompileCompleted()) {
                pw.println(res.getDecompiledFunction().getC());
            } else {
                pw.println("[Decompilation failed: " + res.getErrorMessage() + "]");
            }
            pw.println();
        }

        // 2. Focus on externalMethod - the dispatch function
        pw.println("========================================");
        pw.println("SECTION 2: externalMethod Analysis");
        pw.println("========================================");
        pw.println();

        for (Function f : eanucFuncs) {
            if (f.getName(true).contains("externalMethod")) {
                pw.println("*** CRITICAL: externalMethod dispatch handler ***");
                pw.println("Address: " + f.getEntryPoint());
                pw.println("Size: " + f.getBody().getNumAddresses() + " bytes");
                pw.println();

                // Look at references from this function
                pw.println("Cross-references from externalMethod:");
                ghidra.program.model.symbol.ReferenceManager refMgr = currentProgram.getReferenceManager();
                ghidra.program.model.address.AddressSetView body = f.getBody();
                ghidra.program.model.address.AddressIterator addrIter = body.getAddresses(true);
                while (addrIter.hasNext()) {
                    Address addr = addrIter.next();
                    ghidra.program.model.symbol.Reference[] refs = refMgr.getReferencesFrom(addr);
                    for (ghidra.program.model.symbol.Reference ref : refs) {
                        Function target = currentProgram.getFunctionManager().getFunctionAt(ref.getToAddress());
                        if (target != null) {
                            pw.println("  Calls: " + target.getName(true) + " @ " + ref.getToAddress());
                        }
                    }
                }
                pw.println();
            }
        }

        // 3. Look for dispatch table / IOExternalMethodDispatch structures
        pw.println("========================================");
        pw.println("SECTION 3: Dispatch Table Search");
        pw.println("========================================");
        pw.println();

        // Search for symbols related to dispatch
        SymbolTable symTab = currentProgram.getSymbolTable();
        SymbolIterator symIter = symTab.getAllSymbols(true);
        while (symIter.hasNext()) {
            Symbol sym = symIter.next();
            String name = sym.getName(true);
            if (name != null && (name.contains("sMethods") || name.contains("sDispatch") ||
                name.contains("dispatch") && name.contains("EANUC"))) {
                pw.println("Potential dispatch table: " + name + " @ " + sym.getAddress());
            }
        }

        // 4. Search for entitlement-related strings and references
        pw.println();
        pw.println("========================================");
        pw.println("SECTION 4: Entitlement / Privilege Checks");
        pw.println("========================================");
        pw.println();

        // Search defined strings for entitlement references
        ghidra.program.model.listing.DataIterator dataIter = currentProgram.getListing().getDefinedData(true);
        while (dataIter.hasNext()) {
            Data data = dataIter.next();
            if (data.getDataType() instanceof StringDataType ||
                data.getDataType().getName().contains("string") ||
                data.getDataType().getName().contains("String")) {
                Object val = data.getValue();
                if (val != null) {
                    String s = val.toString();
                    if (s.contains("entitl") || s.contains("Entitl") ||
                        s.contains("privilege") || s.contains("Privilege") ||
                        s.contains("NVMeEAN") || s.contains("EANUC") ||
                        s.contains("com.apple.AppleNVMeEAN")) {
                        pw.println("String @ " + data.getAddress() + ": " + s);

                        // Find references to this string
                        ghidra.program.model.symbol.ReferenceIterator refIter2 =
                            currentProgram.getReferenceManager().getReferencesTo(data.getAddress());
                        while (refIter2.hasNext()) {
                            ghidra.program.model.symbol.Reference ref = refIter2.next();
                            Function caller = currentProgram.getFunctionManager().getFunctionContaining(ref.getFromAddress());
                            if (caller != null) {
                                pw.println("  Referenced by: " + caller.getName(true) + " @ " + ref.getFromAddress());
                            }
                        }
                    }
                }
            }
        }

        // 5. Search for copyClientEntitlement / clientHasPrivilege calls
        pw.println();
        pw.println("========================================");
        pw.println("SECTION 5: Security Check Functions");
        pw.println("========================================");
        pw.println();

        String[] secFuncs = {
            "copyClientEntitlement", "clientHasPrivilege",
            "kIOClientPrivilegeAdministrator", "kIOClientPrivilegeLocalUser",
            "IOUserClient", "clientClose"
        };

        for (Function f : allFuncs) {
            String name = f.getName(true);
            for (String sec : secFuncs) {
                if (name.contains(sec)) {
                    pw.println("Security function: " + name + " @ " + f.getEntryPoint());
                }
            }
        }

        // 6. Decompile key AppleNVMeEAN functions (the provider side)
        pw.println();
        pw.println("========================================");
        pw.println("SECTION 6: Key AppleNVMeEAN Provider Functions");
        pw.println("========================================");
        pw.println();

        String[] keyProviderFuncs = {
            "newUserClient", "eanRead", "eanGetSize", "eraseImage",
            "updateImage", "addImage", "keyIsAllowed", "keyOnAllowList"
        };

        for (Function f : eanFuncs) {
            String name = f.getName(true);
            for (String key : keyProviderFuncs) {
                if (name.contains(key)) {
                    pw.println("--- " + name + " @ " + f.getEntryPoint() + " ---");
                    DecompileResults res = decomp.decompileFunction(f, 60, monitor);
                    if (res.decompileCompleted()) {
                        pw.println(res.getDecompiledFunction().getC());
                    } else {
                        pw.println("[Decompilation failed]");
                    }
                    pw.println();
                }
            }
        }

        // 7. Decompile initWithTask (where entitlement checks often happen)
        pw.println();
        pw.println("========================================");
        pw.println("SECTION 7: initWithTask (Connection-time checks)");
        pw.println("========================================");
        pw.println();

        for (Function f : eanucFuncs) {
            if (f.getName(true).contains("initWithTask")) {
                pw.println("*** initWithTask - where connection-time entitlement checks typically happen ***");
                DecompileResults res = decomp.decompileFunction(f, 60, monitor);
                if (res.decompileCompleted()) {
                    pw.println(res.getDecompiledFunction().getC());
                } else {
                    pw.println("[Decompilation failed]");
                }
            }
        }

        // 8. Decompile start (may also have checks)
        pw.println();
        pw.println("========================================");
        pw.println("SECTION 8: start() function");
        pw.println("========================================");
        pw.println();

        for (Function f : eanucFuncs) {
            if (f.getName(true).contains("::start(")) {
                DecompileResults res = decomp.decompileFunction(f, 60, monitor);
                if (res.decompileCompleted()) {
                    pw.println(res.getDecompiledFunction().getC());
                } else {
                    pw.println("[Decompilation failed]");
                }
            }
        }

        // 9. Raw hex dump around externalMethod entry to find dispatch table
        pw.println();
        pw.println("========================================");
        pw.println("SECTION 9: externalMethod Raw Analysis");
        pw.println("========================================");
        pw.println();

        for (Function f : eanucFuncs) {
            if (f.getName(true).contains("externalMethod")) {
                Address entry = f.getEntryPoint();
                pw.println("externalMethod entry: " + entry);

                // Disassemble the function
                ghidra.program.model.listing.InstructionIterator instrIter =
                    currentProgram.getListing().getInstructions(f.getBody(), true);
                int count = 0;
                while (instrIter.hasNext() && count < 100) {
                    ghidra.program.model.listing.Instruction instr = instrIter.next();
                    pw.println("  " + instr.getAddress() + ": " + instr.toString());
                    count++;
                }
            }
        }

        pw.flush();
        pw.close();
        decomp.dispose();

        println("Output written to: " + outFile.getAbsolutePath());
    }
}

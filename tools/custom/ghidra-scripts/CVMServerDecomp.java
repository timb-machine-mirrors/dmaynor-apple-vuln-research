// CVMServerDecomp.java - Ghidra headless script for CVMServer RE
// Decompiles all functions, filters for JIT/signing/compilation patterns
// @author apple-vuln-research
// @category Analysis

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileOptions;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.symbol.*;

import java.io.*;
import java.util.*;

public class CVMServerDecomp extends GhidraScript {

    private static final String[] JIT_KEYWORDS = {
        "jit", "sign", "codesign", "mmap", "MAP_JIT", "pthread_jit",
        "mprotect", "execute", "compile", "shader", "generate", "validate",
        "vm_protect", "vm_allocate", "SecCode", "SecStatic", "AMFI",
        "amfi", "codesign", "cdhash", "mach_make_memory", "gpu_bundle",
        "sandbox", "trust", "bytecode", "plugin", "xpc_", "mach_msg",
        "bootstrap", "service"
    };

    @Override
    public void run() throws Exception {
        String outputDir = getScriptArgs().length > 0 ? getScriptArgs()[0] :
            "/Users/dmaynor/code/apple-vuln-research/artifacts/ghidra-projects/cvm-re";

        println("CVMServer Decompilation Script Starting...");
        println("Output directory: " + outputDir);
        println("Program: " + currentProgram.getName());
        println("Language: " + currentProgram.getLanguage().getLanguageID());

        // Set up decompiler with explicit simplification style
        DecompInterface decomp = new DecompInterface();
        DecompileOptions options = new DecompileOptions();
        decomp.setOptions(options);
        decomp.setSimplificationStyle("decompile");

        boolean opened = decomp.openProgram(currentProgram);
        println("Decompiler openProgram result: " + opened);

        if (!opened) {
            // Try without options
            println("Retrying decompiler without custom options...");
            decomp.dispose();
            decomp = new DecompInterface();
            opened = decomp.openProgram(currentProgram);
            println("Decompiler retry result: " + opened);
        }

        if (!opened) {
            String lastMsg = decomp.getLastMessage();
            printerr("Failed to open program for decompilation. Last message: " + lastMsg);
            // Still output function list even if decompilation fails
            outputFunctionList(outputDir);
            decomp.dispose();
            return;
        }

        // Collect all functions
        FunctionIterator funcIter = currentProgram.getFunctionManager().getFunctions(true);
        List<Function> allFunctions = new ArrayList<>();
        while (funcIter.hasNext()) {
            allFunctions.add(funcIter.next());
        }
        println("Total functions found: " + allFunctions.size());

        // Buffers for output
        StringBuilder allDecomp = new StringBuilder();
        StringBuilder jitDecomp = new StringBuilder();
        StringBuilder funcList = new StringBuilder();

        allDecomp.append("// CVMServer Full Decompilation\n");
        allDecomp.append("// Binary: " + currentProgram.getExecutablePath() + "\n");
        allDecomp.append("// Functions: " + allFunctions.size() + "\n\n");

        jitDecomp.append("// CVMServer JIT/Signing/Compilation Functions\n");
        jitDecomp.append("// Filtered for security-relevant code paths\n\n");

        funcList.append("# CVMServer Function List\n");
        funcList.append("# Address | Name | Size | Parameter Count\n");
        funcList.append("#------------------------------------------\n");

        int decompiled = 0;
        int jitMatched = 0;

        for (Function func : allFunctions) {
            if (monitor.isCancelled()) break;

            String funcName = func.getName();
            String entryAddr = func.getEntryPoint().toString();
            long bodySize = func.getBody().getNumAddresses();
            int paramCount = func.getParameterCount();

            funcList.append(String.format("0x%s | %s | %d | %d\n",
                entryAddr, funcName, bodySize, paramCount));

            // Decompile
            DecompileResults result = decomp.decompileFunction(func, 120, monitor);
            String decompiledCode = "";

            if (result != null && result.getDecompiledFunction() != null) {
                decompiledCode = result.getDecompiledFunction().getC();
                decompiled++;
            } else {
                String errMsg = (result != null) ? result.getErrorMessage() : "null result";
                decompiledCode = "// DECOMPILATION FAILED for " + funcName + ": " + errMsg + "\n";
                println("Failed to decompile: " + funcName + " - " + errMsg);
            }

            // Add to full decompilation
            allDecomp.append("// ============================================\n");
            allDecomp.append("// Function: " + funcName + " @ 0x" + entryAddr + "\n");
            allDecomp.append("// Size: " + bodySize + " bytes, Params: " + paramCount + "\n");
            allDecomp.append("// ============================================\n");
            allDecomp.append(decompiledCode);
            allDecomp.append("\n\n");

            // Check if function matches JIT/signing keywords
            boolean isJitRelated = false;
            String lowerName = funcName.toLowerCase();
            String lowerCode = decompiledCode.toLowerCase();

            for (String keyword : JIT_KEYWORDS) {
                String lk = keyword.toLowerCase();
                if (lowerName.contains(lk) || lowerCode.contains(lk)) {
                    isJitRelated = true;
                    break;
                }
            }

            if (isJitRelated) {
                jitMatched++;
                jitDecomp.append("// ============================================\n");
                jitDecomp.append("// SECURITY-RELEVANT: " + funcName + " @ 0x" + entryAddr + "\n");
                jitDecomp.append("// Size: " + bodySize + " bytes, Params: " + paramCount + "\n");
                jitDecomp.append("// ============================================\n");
                jitDecomp.append(decompiledCode);
                jitDecomp.append("\n\n");
            }
        }

        // Also dump external references (imported symbols)
        jitDecomp.append("\n// ============================================\n");
        jitDecomp.append("// EXTERNAL SYMBOL REFERENCES\n");
        jitDecomp.append("// ============================================\n");
        SymbolTable symTable = currentProgram.getSymbolTable();
        SymbolIterator extSyms = symTable.getExternalSymbols();
        while (extSyms.hasNext()) {
            Symbol sym = extSyms.next();
            jitDecomp.append("// EXTERN: " + sym.getName() + " @ " + sym.getAddress() + "\n");
        }

        // Write outputs
        writeFile(outputDir + "/cvm_decompiled.c", allDecomp.toString());
        writeFile(outputDir + "/cvm_jit_functions.c", jitDecomp.toString());
        writeFile(outputDir + "/cvm_functions.txt", funcList.toString());

        println("Decompilation complete:");
        println("  Total functions: " + allFunctions.size());
        println("  Successfully decompiled: " + decompiled);
        println("  JIT/signing related: " + jitMatched);
        println("  Output: " + outputDir);

        decomp.dispose();
    }

    private void outputFunctionList(String outputDir) throws IOException {
        StringBuilder funcList = new StringBuilder();
        funcList.append("# CVMServer Function List (decompilation unavailable)\n");
        funcList.append("# Address | Name | Size | Parameter Count\n");
        funcList.append("#------------------------------------------\n");

        FunctionIterator funcIter = currentProgram.getFunctionManager().getFunctions(true);
        while (funcIter.hasNext()) {
            Function func = funcIter.next();
            funcList.append(String.format("0x%s | %s | %d | %d\n",
                func.getEntryPoint().toString(),
                func.getName(),
                func.getBody().getNumAddresses(),
                func.getParameterCount()));
        }
        writeFile(outputDir + "/cvm_functions.txt", funcList.toString());
    }

    private void writeFile(String path, String content) throws IOException {
        File f = new File(path);
        f.getParentFile().mkdirs();
        try (PrintWriter writer = new PrintWriter(new FileWriter(f))) {
            writer.write(content);
        }
        println("Wrote: " + path + " (" + content.length() + " chars)");
    }
}

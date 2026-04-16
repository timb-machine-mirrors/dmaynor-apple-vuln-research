//@category Codex

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressOutOfBoundsException;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.listing.Listing;

public class CrashDecompiler extends GhidraScript {
    private static final int MAX_INSTRUCTIONS = 120;

    private Function nearestFunction(Address address) {
        Function function = getFunctionContaining(address);
        if (function != null) {
            return function;
        }

        Listing listing = currentProgram.getListing();
        function = listing.getFunctionAt(address);
        if (function != null) {
            return function;
        }
        return getFunctionBefore(address);
    }

    private List<String> collectInstructions(Function function) {
        List<String> instructions = new ArrayList<>();
        Listing listing = currentProgram.getListing();
        InstructionIterator iterator = listing.getInstructions(function.getBody(), true);
        while (iterator.hasNext() && instructions.size() < MAX_INSTRUCTIONS) {
            Instruction instruction = iterator.next();
            instructions.add(String.format(
                "%s %s",
                instruction.getAddress(),
                instruction.toString()
            ));
        }
        return instructions;
    }

    private static String escapeJson(String value) {
        StringBuilder escaped = new StringBuilder();
        for (int i = 0; i < value.length(); i++) {
            char c = value.charAt(i);
            switch (c) {
                case '\\':
                    escaped.append("\\\\");
                    break;
                case '"':
                    escaped.append("\\\"");
                    break;
                case '\b':
                    escaped.append("\\b");
                    break;
                case '\f':
                    escaped.append("\\f");
                    break;
                case '\n':
                    escaped.append("\\n");
                    break;
                case '\r':
                    escaped.append("\\r");
                    break;
                case '\t':
                    escaped.append("\\t");
                    break;
                default:
                    if (c < 0x20) {
                        escaped.append(String.format("\\u%04x", (int) c));
                    } else {
                        escaped.append(c);
                    }
            }
        }
        return escaped.toString();
    }

    private static void appendJsonField(StringBuilder builder, String key, String value, boolean trailingComma) {
        builder.append("  \"").append(key).append("\": ");
        if (value == null) {
            builder.append("null");
        } else {
            builder.append("\"").append(escapeJson(value)).append("\"");
        }
        if (trailingComma) {
            builder.append(",");
        }
        builder.append("\n");
    }

    private static void appendJsonArray(StringBuilder builder, String key, List<String> values) {
        builder.append("  \"").append(key).append("\": [\n");
        for (int i = 0; i < values.size(); i++) {
            builder.append("    \"").append(escapeJson(values.get(i))).append("\"");
            if (i + 1 < values.size()) {
                builder.append(",");
            }
            builder.append("\n");
        }
        builder.append("  ]\n");
    }

    private static void writePayload(
        Path outputPath,
        String functionName,
        String functionEntry,
        String decompiledCode,
        List<String> instructions
    ) throws IOException {
        StringBuilder builder = new StringBuilder();
        builder.append("{\n");
        appendJsonField(builder, "function_name", functionName, true);
        appendJsonField(builder, "function_entry", functionEntry, true);
        appendJsonField(builder, "decompiled_code", decompiledCode, true);
        appendJsonArray(builder, "instructions", instructions);
        builder.append("}\n");
        Files.write(outputPath, builder.toString().getBytes(StandardCharsets.UTF_8));
    }

    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 2) {
            throw new IllegalArgumentException("Usage: CrashDecompiler.java <crash_address> <output_json>");
        }

        String crashAddress = args[0];
        Path outputPath = Path.of(args[1]);
        String functionName = null;
        String functionEntry = null;
        String decompiledCode = null;
        List<String> instructions = new ArrayList<>();

        try {
            Address address = toAddr(crashAddress);
            Function function = nearestFunction(address);
            if (function != null) {
                functionName = function.getName();
                functionEntry = function.getEntryPoint().toString();
                instructions = collectInstructions(function);

                DecompInterface decompiler = new DecompInterface();
                decompiler.openProgram(currentProgram);
                DecompileResults result = decompiler.decompileFunction(function, 60, monitor);
                if (result != null && result.decompileCompleted() && result.getDecompiledFunction() != null) {
                    decompiledCode = result.getDecompiledFunction().getC();
                }
                decompiler.dispose();
            }
        } catch (AddressOutOfBoundsException ignored) {
            // Persist the empty payload so the caller can distinguish bad addresses from script failure.
        }

        writePayload(outputPath, functionName, functionEntry, decompiledCode, instructions);
    }
}

import json

from ghidra.app.decompiler import DecompInterface
from ghidra.program.model.address import AddressOutOfBoundsException


def _nearest_function(address):
    function = getFunctionContaining(address)
    if function:
        return function
    listing = currentProgram.getListing()
    function = listing.getFunctionAt(address)
    if function:
        return function
    return getFunctionBefore(address)


def _collect_instructions(function, address):
    instructions = []
    listing = currentProgram.getListing()
    iterator = listing.getInstructions(function.getBody(), True)
    while iterator.hasNext():
        instruction = iterator.next()
        rendered = "{} {} {}".format(
            instruction.getAddress(),
            instruction.getMnemonicString(),
            instruction.getDefaultOperandRepresentationList(),
        )
        instructions.append(rendered)
    if len(instructions) > 120:
        return instructions[:120]
    return instructions


def main():
    args = getScriptArgs()
    if len(args) < 2:
        raise RuntimeError("Usage: CrashDecompiler.py <crash_address> <output_json>")
    crash_address = args[0]
    output_path = args[1]

    payload = {
        "function_name": None,
        "function_entry": None,
        "decompiled_code": None,
        "instructions": [],
    }

    try:
        address = toAddr(crash_address)
    except AddressOutOfBoundsException:
        with open(output_path, "w") as handle:
            json.dump(payload, handle, indent=2)
        return

    function = _nearest_function(address)
    if function:
        payload["function_name"] = function.getName()
        payload["function_entry"] = str(function.getEntryPoint())
        payload["instructions"] = _collect_instructions(function, address)

        decomp = DecompInterface()
        decomp.openProgram(currentProgram)
        result = decomp.decompileFunction(function, 60, monitor)
        if result and result.decompileCompleted():
            payload["decompiled_code"] = result.getDecompiledFunction().getC()

    with open(output_path, "w") as handle:
        json.dump(payload, handle, indent=2)


main()

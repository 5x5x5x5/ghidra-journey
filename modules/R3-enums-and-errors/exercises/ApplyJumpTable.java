// Repairs a jump table that Ghidra couldn't recover.
//
// Module R3 exercise script. A match over a Rust enum often ends in code like
//
//     LEA    RCX, [table]
//     MOVSXD RAX, dword ptr [RCX + RAX*0x4]
//     ADD    RAX, RCX
//     JMP    RAX
//
// Each entry is a signed 4-byte distance from the start of the table. Ghidra
// has to work out how many entries there are, and gives up when it can't
// ("Could not recover jumptable"). You can count them, because you know how
// many variants the enum has. Tell the script, and it does the rest.
//
// It asks for the address of the JMP, the address of the table, and the
// number of entries.
//
// @category Rust
// @author Ghidra Journey

import java.util.ArrayList;

import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.pcode.JumpTable;
import ghidra.program.model.symbol.RefType;
import ghidra.program.model.symbol.SourceType;

public class ApplyJumpTable extends GhidraScript {

    @Override
    public void run() throws Exception {
        Address jump = askAddress("Apply jump table", "Address of the JMP");
        Address table = askAddress("Apply jump table", "Address of the table");
        int count = askInt("Apply jump table", "Number of entries");

        Instruction instruction = getInstructionAt(jump);
        Function function = getFunctionContaining(jump);
        if (instruction == null || function == null || !instruction.getFlowType().isJump() ||
            !instruction.getFlowType().isComputed()) {
            printerr(jump + " is not an indirect JMP inside a function.");
            return;
        }

        // Check every entry before changing anything.
        ArrayList<Address> targets = new ArrayList<>();
        for (int i = 0; i < count; i++) {
            Address target = table.add(getInt(table.add(4L * i)));
            MemoryBlock block = currentProgram.getMemory().getBlock(target);
            if (block == null || !block.isExecute()) {
                printerr("Entry " + i + " leads to " + target +
                    ", and that isn't code. Check the table address and the count.");
                return;
            }
            println("entry " + i + " -> " + target);
            targets.add(target);
        }

        for (Address target : targets) {
            disassemble(target);
            instruction.addOperandReference(0, target, RefType.COMPUTED_JUMP,
                SourceType.USER_DEFINED);
        }
        // This tells the decompiler to use our list instead of its own analysis.
        new JumpTable(jump, targets, true, 0).writeOverride(function);
        CreateFunctionCmd.fixupFunctionBody(currentProgram, function, monitor);
        println("Applied to " + function.getName() + ". Look at it in the decompiler.");
    }
}

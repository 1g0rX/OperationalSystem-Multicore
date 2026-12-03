#include "control_unit.hpp"

#include <sstream>
#include <stdexcept>

DecodedInstruction ControlUnit::decode(uint16_t IR) const noexcept {
    DecodedInstruction instr;
    instr.opcode       = (IR >> 12) & 0x000F;
    instr.regDest      = (IR >> 8)  & 0x000F;
    instr.regF1        = (IR >> 4)  & 0x000F;
    instr.regF2        = IR & 0x000F;
    instr.endereco     = IR & 0x00FF;
    instr.enderecoJump = IR & 0x0FFF;
    return instr;
}

void ControlUnit::dispatchALU(RegisterBank& regBank, ULA& ula,
                              uint16_t opcode, uint16_t regDest,
                              uint16_t regF1, uint16_t regF2) {
    uint16_t val1 = regBank.read(regF1);
    uint16_t val2 = regBank.read(regF2);

    if (!ula.executeOpcode(opcode, val1, val2)) {
        throw std::runtime_error("ControlUnit::dispatchALU - Opcode nao computacional: " +
                                 std::to_string(opcode));
    }
    regBank.write(regDest, static_cast<uint16_t>(ula.result));
}

StepResult ControlUnit::step(int pid, RegisterBank& regBank, ULA& ula,
                             MemoryManager& mmu, uint64_t currentCycle) {
    StepResult result;
    if (haltStatus) {
        result.halted = true;
        return result;
    }

    // 1. FETCH via MMU (tradução de endereço lógico do processo `pid`)
    uint16_t pc = regBank.getPC();
    MemoryAccessResult fetchRes = mmu.readWord(pid, pc, currentCycle);
    uint16_t IR = fetchRes.value;

    regBank.setIR(IR);
    regBank.incrementPC();

    result.instruction     = IR;
    result.memoryAccesses += 1;
    result.memoryCycles   += fetchRes.cycleCost;
    if (!fetchRes.hit) {
        result.pageFaults  += 1;
        result.faultCycles += (fetchRes.cycleCost - arch::RAM_ACCESS_CYCLES);
    }

    // 2. DECODE
    DecodedInstruction instr = decode(IR);

    // 3. EXECUTE
    switch (instr.opcode) {
        case arch::OP_LOAD: {
            uint16_t targetAddr = static_cast<uint16_t>(instr.endereco + arch::OS_RESERVED_MEM);
            MemoryAccessResult loadRes = mmu.readWord(pid, targetAddr, currentCycle);
            regBank.write(instr.regDest, loadRes.value);

            result.memoryAccesses += 1;
            result.memoryCycles   += loadRes.cycleCost;
            if (!loadRes.hit) {
                result.pageFaults  += 1;
                result.faultCycles += (loadRes.cycleCost - arch::RAM_ACCESS_CYCLES);
            }
            break;
        }

        case arch::OP_STORE: {
            uint16_t targetAddr = static_cast<uint16_t>(instr.endereco + arch::OS_RESERVED_MEM);
            uint16_t val = regBank.read(instr.regDest);
            MemoryAccessResult storeRes = mmu.writeWord(pid, targetAddr, val, currentCycle);

            result.memoryAccesses += 1;
            result.memoryCycles   += storeRes.cycleCost;
            if (!storeRes.hit) {
                result.pageFaults  += 1;
                result.faultCycles += (storeRes.cycleCost - arch::RAM_ACCESS_CYCLES);
            }
            break;
        }

        case arch::OP_ADD:
        case arch::OP_SUB:
        case arch::OP_AND:
        case arch::OP_OR:
            dispatchALU(regBank, ula, instr.opcode, instr.regDest, instr.regF1, instr.regF2);
            break;

        case arch::OP_BEQ: {
            ula.execute(ALUOperation::SUB, regBank.read(instr.regDest), regBank.read(instr.regF1));
            if (ula.result == 0) {
                regBank.setPC(static_cast<uint16_t>(instr.endereco + arch::OS_RESERVED_MEM));
            }
            break;
        }

        case arch::OP_JUMP:
            regBank.setPC(static_cast<uint16_t>(instr.enderecoJump + arch::OS_RESERVED_MEM));
            break;

        case arch::OP_HALT:
            haltStatus = true;
            result.halted = true;
            break;

        default: {
            std::ostringstream oss;
            oss << "ControlUnit::step - Opcode invalido detectado: 0x"
                << std::hex << std::uppercase << instr.opcode;
            throw std::runtime_error(oss.str());
        }
    }

    return result;
}

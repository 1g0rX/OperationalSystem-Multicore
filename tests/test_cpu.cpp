#include "../src/cpu/core.hpp"
#include "../src/cpu/registers/register_bank.hpp"
#include "../src/cpu/ula/ula.hpp"
#include "../src/memory/memory_manager.hpp"

#include <cassert>
#include <iostream>
#include <stdexcept>

int main() {
    // 1. RegisterBank & CPUContext
    RegisterBank rb;
    rb.write(0, 0x1234);
    rb.write(7, 0xABCD);
    rb.setPC(0x0205);
    rb.setIR(0x2201);
    CPUContext ctx = rb.getContext();
    rb.reset();
    assert(rb.read(0) == 0 && rb.getPC() == 0);
    rb.setContext(ctx);
    assert(rb.read(0) == 0x1234 && rb.read(7) == 0xABCD && rb.getPC() == 0x0205 && rb.getIR() == 0x2201);

    bool threw = false;
    try { rb.read(8); } catch (const std::out_of_range&) { threw = true; }
    assert(threw);

    // 2. ULA
    ULA ula;
    ula.execute(ALUOperation::ADD, 10, 25);
    assert(ula.result == 35 && !ula.overflow);
    ula.execute(ALUOperation::ADD, 32767, 1);
    assert(ula.overflow);
    ula.execute(ALUOperation::SUB, 20, 8);
    assert(ula.result == 12 && !ula.overflow);
    ula.execute(ALUOperation::AND_OP, 0x00F0, 0x003C);
    assert(ula.result == 0x0030);
    ula.execute(ALUOperation::OR_OP, 0x00F0, 0x000F);
    assert(ula.result == 0x00FF);

    // 3. CPUCore + MMU (soma simples: C = A + B)
    MemoryManager mmu(8, ReplacementPolicy::LRU);
    std::vector<uint16_t> prog = {
        0x100A, // LOAD R0, [0x0A]
        0x110B, // LOAD R1, [0x0B]
        0x2201, // ADD  R2, R0, R1
        0x320C, // STORE R2, [0x0C]
        0xF000  // HALT
    };
    std::vector<std::pair<uint16_t, uint16_t>> data = {
        {0x0A, 5}, {0x0B, 7}, {0x0C, 0}
    };
    mmu.loadProcessImage(1, prog, data);

    CPUCore core(0);
    CPUContext initCtx;
    initCtx.PC = arch::OS_RESERVED_MEM;
    core.loadProcess(1, initCtx, false);

    uint64_t cycle = 0;
    StepResult res;
    do {
        res = core.executeStep(mmu, cycle++);
    } while (!res.halted);

    assert(core.getRegisterBank().read(2) == 12);
    assert(mmu.inspectWord(1, arch::OS_RESERVED_MEM + 0x0C) == 12);

    std::cout << "[OK] test_cpu passou em todas as assercoes.\n";
    return 0;
}

#include "core.hpp"

CPUCore::CPUCore(uint32_t id) : coreId(id) {
    reset();
}

void CPUCore::reset() {
    regBank.reset();
    regBank.setPC(arch::OS_RESERVED_MEM);
    controlUnit.reset();
    currentPid             = -1;
    quantumUsed            = 0;
    contextSwitchRemaining = 0;
    ioStallRemaining       = 0;
    metrics                = CoreMetrics{};
    metrics.coreId         = coreId;
}

void CPUCore::loadProcess(int pid, const CPUContext& ctx, bool applySwitchPenalty) {
    currentPid = pid;
    regBank.setContext(ctx);
    controlUnit.reset();
    quantumUsed = 0;
    metrics.processesServed++;
    if (applySwitchPenalty) {
        contextSwitchRemaining = arch::CONTEXT_SWITCH_CYCLES;
    }
}

CPUContext CPUCore::unloadProcess(bool countContextSwitch) {
    CPUContext saved = regBank.getContext();
    currentPid = -1;
    quantumUsed = 0;
    controlUnit.reset();
    if (countContextSwitch) {
        metrics.contextSwitches++;
    }
    return saved;
}

StepResult CPUCore::executeStep(MemoryManager& mmu, uint64_t currentCycle) {
    StepResult res = controlUnit.step(currentPid, regBank, ula, mmu, currentCycle);
    metrics.busyCycles++;
    metrics.instructionsExecuted++;
    quantumUsed++;
    if (res.faultCycles > 0) {
        ioStallRemaining += res.faultCycles;
    }
    return res;
}

void CPUCore::tickContextSwitch() noexcept {
    if (contextSwitchRemaining > 0) {
        contextSwitchRemaining--;
        metrics.contextSwitchCycles++;
    }
}

void CPUCore::tickIOStall() noexcept {
    if (ioStallRemaining > 0) {
        ioStallRemaining--;
        metrics.ioStallCycles++;
    }
}

void CPUCore::tickIdle() noexcept {
    metrics.idleCycles++;
}

void CPUCore::addIOStall(uint32_t cycles) noexcept {
    ioStallRemaining += cycles;
}

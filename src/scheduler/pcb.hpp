#ifndef PCB_HPP
#define PCB_HPP

#include "../cpu/registers/register_bank.hpp"
#include "../defines.hpp"
#include <cstdint>
#include <string>

/**
 * ============================================================================
 * @file pcb.hpp
 * @brief Process Control Block (PCB) para processos no simulador multicore.
 * ============================================================================
 * Armazena identidade, estado no ciclo de vida, metadados de escalonamento
 * (prioridade e estimativa de burst), contexto de hardware da CPU (R0..R7,
 * PC, IR) e contadores individuais de telemetria.
 */

enum class ProcessState {
    NEW,
    READY,
    RUNNING,
    TERMINATED,
    ERROR
};

inline std::string processStateToString(ProcessState s) {
    switch (s) {
        case ProcessState::NEW:        return "NEW";
        case ProcessState::READY:      return "READY";
        case ProcessState::RUNNING:    return "RUNNING";
        case ProcessState::TERMINATED: return "TERMINATED";
        case ProcessState::ERROR:      return "ERROR";
    }
    return "UNKNOWN";
}

struct PCB {
    int pid             = 0;
    std::string name;
    ProcessState state  = ProcessState::NEW;

    // Parâmetros de escalonamento
    int priority            = 5;  ///< Menor valor numérico = maior prioridade (1 = mais alta)
    uint32_t estimatedBurst = 10; ///< Estimativa inicial de instruções (para SJN)
    uint32_t remainingBurst = 10; ///< Estimativa restante (atualizada durante a execução)

    // Contexto salvo de hardware (para preempção / troca de contexto)
    CPUContext context;

    // Métricas temporais e de execução
    uint64_t arrivalCycle         = 0;
    uint64_t firstStartCycle      = 0;
    bool hasStarted               = false;
    uint64_t finishCycle          = 0;
    uint64_t waitingCycles        = 0;
    uint64_t cpuCycles            = 0;
    uint64_t ioStallCycles        = 0;
    uint64_t executedInstructions = 0;
    uint64_t memoryAccesses       = 0;
    uint64_t pageFaults           = 0;
    uint32_t contextSwitches      = 0;
    int lastCoreId                = -1;
    std::string errorMessage;

    PCB() {
        context.R.fill(0);
        context.PC = arch::OS_RESERVED_MEM;
        context.IR = 0;
    }

    uint64_t turnaroundCycles() const noexcept {
        return (finishCycle >= arrivalCycle) ? (finishCycle - arrivalCycle) : 0;
    }

    uint64_t responseCycles() const noexcept {
        return (hasStarted && firstStartCycle >= arrivalCycle) ? (firstStartCycle - arrivalCycle) : 0;
    }
};

#endif // PCB_HPP

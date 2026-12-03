#ifndef SIMULATOR_HPP
#define SIMULATOR_HPP

#include "../cpu/core.hpp"
#include "../defines.hpp"
#include "../loader/job_parser.hpp"
#include "../loader/logger.hpp"
#include "../memory/memory_manager.hpp"
#include "../scheduler/pcb.hpp"
#include "../scheduler/scheduler.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

/**
 * ============================================================================
 * @file simulator.hpp
 * @brief Núcleo determinístico do Simulador Multicore RISC 16-bits.
 * ============================================================================
 */

struct SimulationConfig {
    uint32_t numCores             = arch::DEFAULT_NUM_CORES;
    SchedulingPolicy schedPolicy  = SchedulingPolicy::FCFS;
    ExecutionMode execMode        = ExecutionMode::NON_PREEMPTIVE;
    uint32_t quantum              = arch::DEFAULT_QUANTUM;
    ReplacementPolicy memPolicy   = ReplacementPolicy::LRU;
    size_t physicalFrames         = arch::DEFAULT_PHYSICAL_FRAMES;
    bool verbose                  = false;
};

class MulticoreSimulator {
private:
    SimulationConfig config;
    MemoryManager mmu;
    Scheduler scheduler;
    std::vector<CPUCore> cores;

    std::unordered_map<int, PCB> processTable;
    std::vector<int> pidOrder;
    uint64_t globalCycle = 0;

    SimulationReport buildReport() const;

public:
    explicit MulticoreSimulator(const SimulationConfig& cfg);

    /** Lê todo o lote inicial de arquivos do disco, carrega na MMU e trava admissão. */
    void loadBatchFromFiles(const std::vector<std::string>& jobFiles);

    /** Carrega um lote a partir de programas já parseados em memória e trava admissão. */
    void loadBatchFromPrograms(const std::vector<JobProgram>& programs);

    /**
     * @brief Tenta admitir um novo processo após o travamento do lote.
     * Sempre lança std::logic_error se o lote já estiver travado.
     */
    void admitProcessAfterStart(const JobProgram& prog);

    /** Executa toda a simulação de forma determinística até concluir todos os processos. */
    SimulationReport run();

    const MemoryManager& getMMU() const noexcept { return mmu; }
    const Scheduler& getScheduler() const noexcept { return scheduler; }
};

#endif // SIMULATOR_HPP

#include "../src/kernel/simulator.hpp"

#include <cassert>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {

JobProgram makeLoopJob(const std::string& name, uint16_t count, int prio, uint32_t estBurst) {
    JobProgram j;
    j.name           = name;
    j.priority       = prio;
    j.estimatedBurst = estBurst;
    // Mesmo padrão do job3_loop do baseline: decrementa contador até 0
    j.instructions = {
        0x100A, // LOAD R0, [0x0A] (0)
        0x110B, // LOAD R1, [0x0B] (1)
        0x130C, // LOAD R3, [0x0C] (count)
        0x7308, // BEQ  R3, R0, 0x08 (HALT)
        0x4331, // SUB  R3, R3, R1
        0x330C, // STORE R3, [0x0C]
        0x8003, // JUMP 0x003
        0x330C, // STORE R3, [0x0C]
        0xF000  // HALT
    };
    j.variables = {
        {0x0A, 0},
        {0x0B, 1},
        {0x0C, count}
    };
    return j;
}

} // namespace

int main() {
    std::vector<JobProgram> batch = {
        makeLoopJob("loop_a", 12, 3, 55),
        makeLoopJob("loop_b", 12, 1, 55),
        makeLoopJob("loop_c", 6,  2, 30),
        makeLoopJob("loop_d", 6,  4, 30)
    };

    // 1. Baseline 1-core vs Multicore 4-cores (FCFS Não Preemptivo)
    SimulationConfig cfg1;
    cfg1.numCores       = 1;
    cfg1.schedPolicy    = SchedulingPolicy::FCFS;
    cfg1.execMode       = ExecutionMode::NON_PREEMPTIVE;
    cfg1.memPolicy      = ReplacementPolicy::LRU;
    cfg1.physicalFrames = 16;

    MulticoreSimulator sim1(cfg1);
    sim1.loadBatchFromPrograms(batch);

    // Garante proibição de entrada de novos processos após carga do lote
    bool admissionBlocked = false;
    try {
        sim1.admitProcessAfterStart(makeLoopJob("intruso", 2, 1, 10));
    } catch (const std::logic_error&) {
        admissionBlocked = true;
    }
    assert(admissionBlocked);

    SimulationReport rep1 = sim1.run();

    SimulationConfig cfg4 = cfg1;
    cfg4.numCores = 4;
    MulticoreSimulator sim4(cfg4);
    sim4.loadBatchFromPrograms(batch);
    SimulationReport rep4 = sim4.run();

    assert(rep1.totalJobs == 4 && rep4.totalJobs == 4);
    assert(rep4.makespanCycles < rep1.makespanCycles); // Speedup real multicore!
    assert(rep4.globalThroughputJobsPer1kCycles > rep1.globalThroughputJobsPer1kCycles);
    for (const auto& p : rep4.processes) {
        assert(p.state == ProcessState::TERMINATED);
        assert(p.context.R[3] == 0); // Contador zerado corretamente!
    }

    // 2. Modo Preemptivo (RR com quantum=4) preservando integridade de registradores após trocas de contexto
    SimulationConfig cfgRR;
    cfgRR.numCores       = 2;
    cfgRR.schedPolicy    = SchedulingPolicy::RR;
    cfgRR.execMode       = ExecutionMode::PREEMPTIVE;
    cfgRR.quantum        = 4;
    cfgRR.memPolicy      = ReplacementPolicy::LRU;
    cfgRR.physicalFrames = 16;

    MulticoreSimulator simRR(cfgRR);
    simRR.loadBatchFromPrograms(batch);
    SimulationReport repRR = simRR.run();

    assert(repRR.totalContextSwitches > 0);
    for (const auto& p : repRR.processes) {
        assert(p.state == ProcessState::TERMINATED);
        assert(p.context.R[3] == 0);
        assert(p.context.R[1] == 1);
    }

    std::cout << "[OK] test_multicore passou em todas as assercoes (Speedup 4c vs 1c = "
              << (static_cast<double>(rep1.makespanCycles) / static_cast<double>(rep4.makespanCycles))
              << "x, ContextSwitches RR = " << repRR.totalContextSwitches << ").\n";
    return 0;
}

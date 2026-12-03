#ifndef LOGGER_HPP
#define LOGGER_HPP

#include "../cpu/core.hpp"
#include "../memory/memory_manager.hpp"
#include "../scheduler/pcb.hpp"
#include "../scheduler/scheduler.hpp"
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

/**
 * ============================================================================
 * @file logger.hpp
 * @brief Coleta estruturada e exportação de métricas da simulação (.log e .csv).
 * ============================================================================
 */

struct SimulationReport {
    // Configuração executada
    uint32_t numCores             = 0;
    SchedulingPolicy schedPolicy  = SchedulingPolicy::FCFS;
    ExecutionMode execMode        = ExecutionMode::NON_PREEMPTIVE;
    uint32_t quantum              = 0;
    ReplacementPolicy memPolicy   = ReplacementPolicy::LRU;
    size_t physicalFrames         = 0;
    size_t totalJobs              = 0;

    // Métricas globais exigidas pela especificação
    uint64_t makespanCycles                  = 0;
    uint64_t totalInstructions               = 0;
    uint64_t totalContextSwitches            = 0;
    double avgWaitingTime                    = 0.0;
    double avgTurnaroundTime                 = 0.0;
    double avgResponseTime                   = 0.0;
    double avgCpuUtilizationPercent          = 0.0;
    double globalThroughputJobsPer1kCycles   = 0.0;
    double globalIPC                         = 0.0;

    // Eficiência individual por núcleo (%)
    std::vector<double> perCoreEfficiencyPercent;
    std::vector<CoreMetrics> coreMetrics;

    // Telemetria da MMU (Modelo Tanenbaum)
    MemoryStats memoryStats;

    // Estado final e métricas por processo
    std::vector<PCB> processes;
};

class MetricsLogger {
public:
    static void printSummary(const SimulationReport& report, std::ostream& out = std::cout);
    static bool writeLogFile(const std::string& logPath, const SimulationReport& report);
    static bool appendCsvRow(const std::string& csvPath,
                             const SimulationReport& report,
                             const std::string& scenarioTag = "default");
};

#endif // LOGGER_HPP

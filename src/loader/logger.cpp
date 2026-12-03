#include "logger.hpp"

#include <fstream>
#include <iomanip>
#include <sstream>

namespace {

void formatReport(const SimulationReport& r, std::ostream& out, bool includePerProcess) {
    out << "================================================================================\n";
    out << "  SIMULADOR DE ARQUITETURA MULTICORE RISC 16-BITS - RELATORIO DE SIMULACAO\n";
    out << "================================================================================\n";
    out << "Configuracao:\n";
    out << "  Nucleos (n)            : " << r.numCores << "\n";
    out << "  Escalonamento          : " << schedulingPolicyToString(r.schedPolicy)
        << " (" << executionModeToString(r.execMode) << ")\n";
    out << "  Quantum                : " << r.quantum << " instrucoes\n";
    out << "  Memoria (Tanenbaum)    : 16 bits (12b bloco + 4b offset = 16 palavras/bloco)\n";
    out << "  RAM Fisica Unificada   : " << r.physicalFrames << " quadros ("
        << (r.physicalFrames * arch::BLOCK_SIZE) << " palavras)\n";
    out << "  Politica Substituicao  : " << replacementPolicyToString(r.memPolicy) << "\n";
    out << "  Processos no Lote      : " << r.totalJobs << " (admissao travada em t=0)\n";
    out << "--------------------------------------------------------------------------------\n";
    out << std::fixed << std::setprecision(2);
    out << "Metricas Globais:\n";
    out << "  Makespan (ciclos)      : " << r.makespanCycles << "\n";
    out << "  Instrucoes Executadas  : " << r.totalInstructions << "\n";
    out << "  Trocas de Contexto     : " << r.totalContextSwitches << "\n";
    out << "  Tempo Medio de Espera  : " << r.avgWaitingTime << " ciclos\n";
    out << "  Tempo Medio de Retorno : " << r.avgTurnaroundTime << " ciclos\n";
    out << "  Tempo Medio de Resposta: " << r.avgResponseTime << " ciclos\n";
    out << "  Utilizacao Media CPU   : " << r.avgCpuUtilizationPercent << " %\n";
    out << "  Throughput Global      : " << std::setprecision(4) << r.globalThroughputJobsPer1kCycles
        << " jobs / 1000 ciclos (" << r.globalIPC << " IPC)\n";
    out << std::setprecision(2);
    out << "--------------------------------------------------------------------------------\n";
    out << "Eficiencia por Nucleo:\n";
    for (size_t i = 0; i < r.coreMetrics.size(); ++i) {
        const auto& cm = r.coreMetrics[i];
        double eff = (i < r.perCoreEfficiencyPercent.size()) ? r.perCoreEfficiencyPercent[i] : 0.0;
        out << "  Core " << cm.coreId
            << " | Eficiencia: " << std::setw(6) << eff << "%"
            << " | Busy: " << std::setw(6) << cm.busyCycles
            << " | Idle: " << std::setw(6) << cm.idleCycles
            << " | IOStall: " << std::setw(6) << cm.ioStallCycles
            << " | CtxSw: " << std::setw(4) << cm.contextSwitchCycles
            << " | Inst: " << std::setw(5) << cm.instructionsExecuted << "\n";
    }
    out << "--------------------------------------------------------------------------------\n";
    out << "Metricas de Memoria (Modelo Tanenbaum):\n";
    out << "  Acessos Totais         : " << r.memoryStats.totalAccesses
        << " (Leituras: " << r.memoryStats.reads << ", Escritas: " << r.memoryStats.writes << ")\n";
    out << "  Hits / Block Faults    : " << r.memoryStats.hits << " / " << r.memoryStats.faults
        << " (Hit Ratio: " << r.memoryStats.hitRatioPercent() << "%)\n";
    out << "  Substituicoes (Evict)  : " << r.memoryStats.evictions
        << " (Write-backs dirty: " << r.memoryStats.writeBacks << ")\n";
    out << "  Ciclos Totais Memoria  : " << r.memoryStats.totalMemoryCycles << "\n";

    if (includePerProcess) {
        out << "--------------------------------------------------------------------------------\n";
        out << "Detalhamento por Processo:\n";
        out << "  PID | Nome                      | Estado     | Prio | Burst | Espera | Retorno | Inst  | Faults | CtxSw\n";
        for (const auto& p : r.processes) {
            out << "  " << std::setw(3) << p.pid
                << " | " << std::left << std::setw(25) << p.name.substr(0, 25) << std::right
                << " | " << std::left << std::setw(10) << processStateToString(p.state) << std::right
                << " | " << std::setw(4) << p.priority
                << " | " << std::setw(5) << p.estimatedBurst
                << " | " << std::setw(6) << p.waitingCycles
                << " | " << std::setw(7) << p.turnaroundCycles()
                << " | " << std::setw(5) << p.executedInstructions
                << " | " << std::setw(6) << p.pageFaults
                << " | " << std::setw(5) << p.contextSwitches << "\n";
        }
        out << "--------------------------------------------------------------------------------\n";
        out << "Contexto Final dos Registradores (PC, IR, R0..R7):\n";
        for (const auto& p : r.processes) {
            out << "  PID " << std::setw(2) << p.pid << " (" << p.name << "): "
                << std::hex << std::uppercase << std::setfill('0')
                << "PC=0x" << std::setw(4) << p.context.PC
                << " IR=0x" << std::setw(4) << p.context.IR;
            for (size_t rIdx = 0; rIdx < 8; ++rIdx) {
                out << " R" << std::dec << rIdx << "=0x"
                    << std::hex << std::setw(4) << p.context.R[rIdx];
            }
            out << std::dec << std::setfill(' ') << "\n";
        }
    }
    out << "================================================================================\n";
}

} // namespace

void MetricsLogger::printSummary(const SimulationReport& report, std::ostream& out) {
    formatReport(report, out, false);
}

bool MetricsLogger::writeLogFile(const std::string& logPath, const SimulationReport& report) {
    std::ofstream file(logPath);
    if (!file.is_open()) {
        std::cerr << "[MetricsLogger] Erro ao criar arquivo de log: " << logPath << std::endl;
        return false;
    }
    formatReport(report, file, true);
    return true;
}

bool MetricsLogger::appendCsvRow(const std::string& csvPath,
                                 const SimulationReport& r,
                                 const std::string& scenarioTag) {
    bool needsHeader = true;
    {
        std::ifstream check(csvPath);
        if (check.good() && check.peek() != std::ifstream::traits_type::eof()) {
            needsHeader = false;
        }
    }

    std::ofstream file(csvPath, std::ios::app);
    if (!file.is_open()) {
        std::cerr << "[MetricsLogger] Erro ao abrir CSV: " << csvPath << std::endl;
        return false;
    }

    if (needsHeader) {
        file << "scenario,cores,sched_policy,exec_mode,quantum,mem_policy,frames,jobs,"
             << "makespan_cycles,total_instructions,context_switches,"
             << "avg_waiting_cycles,avg_turnaround_cycles,avg_response_cycles,"
             << "avg_cpu_util_pct,throughput_jobs_per_1k,ipc,"
             << "mem_accesses,mem_hits,mem_faults,mem_hit_ratio_pct,mem_evictions,mem_writebacks\n";
    }

    file << scenarioTag << ","
         << r.numCores << ","
         << schedulingPolicyToString(r.schedPolicy) << ","
         << executionModeToString(r.execMode) << ","
         << r.quantum << ","
         << replacementPolicyToString(r.memPolicy) << ","
         << r.physicalFrames << ","
         << r.totalJobs << ","
         << r.makespanCycles << ","
         << r.totalInstructions << ","
         << r.totalContextSwitches << ","
         << std::fixed << std::setprecision(4)
         << r.avgWaitingTime << ","
         << r.avgTurnaroundTime << ","
         << r.avgResponseTime << ","
         << r.avgCpuUtilizationPercent << ","
         << r.globalThroughputJobsPer1kCycles << ","
         << r.globalIPC << ","
         << r.memoryStats.totalAccesses << ","
         << r.memoryStats.hits << ","
         << r.memoryStats.faults << ","
         << r.memoryStats.hitRatioPercent() << ","
         << r.memoryStats.evictions << ","
         << r.memoryStats.writeBacks << "\n";

    return true;
}

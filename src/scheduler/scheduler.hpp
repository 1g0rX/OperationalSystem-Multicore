#ifndef SCHEDULER_HPP
#define SCHEDULER_HPP

#include "pcb.hpp"
#include "../defines.hpp"
#include <cstdint>
#include <deque>
#include <string>
#include <unordered_map>

/**
 * ============================================================================
 * @file scheduler.hpp
 * @brief Escalonador Multicore com 4 Políticas Clássicas e Trava de Lote.
 * ============================================================================
 * Políticas suportadas:
 *   - FCFS     (First Come, First Served)
 *   - SJN      (Shortest Job Next)
 *   - RR       (Round Robin)
 *   - PRIORITY (Escalonamento por Prioridade; menor valor = maior prioridade)
 *
 * Modos de execução exigidos:
 *   - NON_PREEMPTIVE: tarefas executam até a conclusão sem interrupções.
 *   - PREEMPTIVE:     tarefas respeitam um quantum de tempo, exigindo
 *                     salvamento e troca de contexto (e preempção por
 *                     prioridade/tempo restante quando aplicável).
 *
 * Restrição de Lote Fechado:
 *   Após lockBatch(), qualquer tentativa de admitir um novo processo é
 *   estritamente rejeitada com std::logic_error.
 */

enum class SchedulingPolicy {
    FCFS,
    SJN,
    RR,
    PRIORITY
};

enum class ExecutionMode {
    NON_PREEMPTIVE,
    PREEMPTIVE
};

inline std::string schedulingPolicyToString(SchedulingPolicy p) {
    switch (p) {
        case SchedulingPolicy::FCFS:     return "FCFS";
        case SchedulingPolicy::SJN:      return "SJN";
        case SchedulingPolicy::RR:       return "RR";
        case SchedulingPolicy::PRIORITY: return "PRIORITY";
    }
    return "UNKNOWN";
}

inline std::string executionModeToString(ExecutionMode m) {
    return (m == ExecutionMode::PREEMPTIVE) ? "PREEMPTIVE" : "NON_PREEMPTIVE";
}

class Scheduler {
private:
    SchedulingPolicy policy;
    ExecutionMode mode;
    uint32_t quantum;
    bool batchLocked = false;

    std::deque<int> readyQueue;

public:
    Scheduler(SchedulingPolicy policy = SchedulingPolicy::FCFS,
              ExecutionMode mode = ExecutionMode::NON_PREEMPTIVE,
              uint32_t quantum = arch::DEFAULT_QUANTUM);

    /** Reinicia a fila e destrava o lote (para uma nova simulação). */
    void reset();

    /**
     * @brief Admite um processo do lote inicial antes do início da execução.
     * @throws std::logic_error se o lote já estiver travado (em execução).
     */
    void admitInitialProcess(PCB& pcb);

    /** Trava a fila de admissão: proíbe estritamente novos processos durante a execução. */
    void lockBatch() noexcept { batchLocked = true; }
    bool isBatchLocked() const noexcept { return batchLocked; }

    /** Reinsere na fila de prontos um processo já admitido que sofreu preempção. */
    void requeuePreempted(PCB& pcb);

    /** Seleciona e remove o próximo PID pronto conforme a política configurada. Retorna -1 se vazia. */
    int selectNext(const std::unordered_map<int, PCB>& processTable);

    /** Verifica se o processo atualmente executando em um núcleo deve sofrer preempção. */
    bool shouldPreempt(const PCB& runningPcb,
                       uint32_t quantumUsed,
                       const std::unordered_map<int, PCB>& processTable) const;

    bool hasReadyProcess() const noexcept { return !readyQueue.empty(); }
    size_t readyCount() const noexcept { return readyQueue.size(); }
    const std::deque<int>& getReadyQueue() const noexcept { return readyQueue; }

    SchedulingPolicy getPolicy() const noexcept { return policy; }
    ExecutionMode getMode() const noexcept { return mode; }
    uint32_t getQuantum() const noexcept { return quantum; }
};

#endif // SCHEDULER_HPP

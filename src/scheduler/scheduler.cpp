#include "scheduler.hpp"

#include <algorithm>
#include <stdexcept>

Scheduler::Scheduler(SchedulingPolicy p, ExecutionMode m, uint32_t q)
    : policy(p), mode(m), quantum(q == 0 ? 1 : q), batchLocked(false) {}

void Scheduler::reset() {
    readyQueue.clear();
    batchLocked = false;
}

void Scheduler::admitInitialProcess(PCB& pcb) {
    if (batchLocked) {
        throw std::logic_error(
            "Scheduler::admitInitialProcess - Operacao proibida: "
            "a entrada de novos processos durante a execucao do lote e estritamente proibida.");
    }
    pcb.state = ProcessState::READY;
    readyQueue.push_back(pcb.pid);
}

void Scheduler::requeuePreempted(PCB& pcb) {
    pcb.state = ProcessState::READY;
    readyQueue.push_back(pcb.pid);
}

int Scheduler::selectNext(const std::unordered_map<int, PCB>& processTable) {
    if (readyQueue.empty()) {
        return -1;
    }

    if (policy == SchedulingPolicy::FCFS || policy == SchedulingPolicy::RR) {
        int pid = readyQueue.front();
        readyQueue.pop_front();
        return pid;
    }

    if (policy == SchedulingPolicy::SJN) {
        auto bestIt = readyQueue.begin();
        for (auto it = readyQueue.begin(); it != readyQueue.end(); ++it) {
            const PCB& cand = processTable.at(*it);
            const PCB& best = processTable.at(*bestIt);
            uint32_t candBurst = (mode == ExecutionMode::PREEMPTIVE) ? cand.remainingBurst : cand.estimatedBurst;
            uint32_t bestBurst = (mode == ExecutionMode::PREEMPTIVE) ? best.remainingBurst : best.estimatedBurst;
            if (candBurst < bestBurst || (candBurst == bestBurst && cand.pid < best.pid)) {
                bestIt = it;
            }
        }
        int selected = *bestIt;
        readyQueue.erase(bestIt);
        return selected;
    }

    // SchedulingPolicy::PRIORITY (menor valor numérico = maior prioridade)
    auto bestIt = readyQueue.begin();
    for (auto it = readyQueue.begin(); it != readyQueue.end(); ++it) {
        const PCB& cand = processTable.at(*it);
        const PCB& best = processTable.at(*bestIt);
        if (cand.priority < best.priority) {
            bestIt = it;
        }
        // Em caso de empate na prioridade, mantém ordem FIFO da fila (estabilidade)
    }
    int selected = *bestIt;
    readyQueue.erase(bestIt);
    return selected;
}

bool Scheduler::shouldPreempt(const PCB& runningPcb,
                              uint32_t quantumUsed,
                              const std::unordered_map<int, PCB>& processTable) const {
    // No cenário não preemptivo, nenhuma tarefa é interrompida antes do término
    if (mode == ExecutionMode::NON_PREEMPTIVE) {
        return false;
    }

    // Sem outros processos prontos na fila, não há motivo para troca de contexto
    if (readyQueue.empty()) {
        return false;
    }

    // No cenário preemptivo, todas as tarefas respeitam o quantum configurado
    if (quantumUsed >= quantum) {
        return true;
    }

    // Preempção imediata adicional por prioridade ou menor tempo restante (SRTF)
    if (policy == SchedulingPolicy::PRIORITY) {
        for (int pid : readyQueue) {
            const PCB& cand = processTable.at(pid);
            if (cand.priority < runningPcb.priority) {
                return true;
            }
        }
    } else if (policy == SchedulingPolicy::SJN) {
        for (int pid : readyQueue) {
            const PCB& cand = processTable.at(pid);
            if (cand.remainingBurst < runningPcb.remainingBurst) {
                return true;
            }
        }
    }

    return false;
}

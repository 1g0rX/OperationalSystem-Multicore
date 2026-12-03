#include "../src/scheduler/scheduler.hpp"

#include <cassert>
#include <iostream>
#include <stdexcept>
#include <unordered_map>

namespace {
PCB makePcb(int pid, int prio, uint32_t burst) {
    PCB p;
    p.pid            = pid;
    p.name           = "P" + std::to_string(pid);
    p.priority       = prio;
    p.estimatedBurst = burst;
    p.remainingBurst = burst;
    return p;
}
} // namespace

int main() {
    // 1. Trava estrita de admissão após lockBatch()
    {
        Scheduler sched(SchedulingPolicy::FCFS, ExecutionMode::NON_PREEMPTIVE, 4);
        PCB p1 = makePcb(1, 5, 10);
        sched.admitInitialProcess(p1);
        sched.lockBatch();
        PCB p2 = makePcb(2, 1, 5);
        bool blocked = false;
        try {
            sched.admitInitialProcess(p2);
        } catch (const std::logic_error&) {
            blocked = true;
        }
        assert(blocked);
    }

    // 2. FCFS
    {
        std::unordered_map<int, PCB> table = {
            {1, makePcb(1, 5, 30)},
            {2, makePcb(2, 1, 5)},
            {3, makePcb(3, 3, 10)}
        };
        Scheduler sched(SchedulingPolicy::FCFS, ExecutionMode::NON_PREEMPTIVE, 4);
        sched.admitInitialProcess(table[1]);
        sched.admitInitialProcess(table[2]);
        sched.admitInitialProcess(table[3]);
        sched.lockBatch();
        assert(sched.selectNext(table) == 1);
        assert(sched.selectNext(table) == 2);
        assert(sched.selectNext(table) == 3);
    }

    // 3. SJN
    {
        std::unordered_map<int, PCB> table = {
            {1, makePcb(1, 5, 30)},
            {2, makePcb(2, 5, 5)},
            {3, makePcb(3, 5, 12)}
        };
        Scheduler sched(SchedulingPolicy::SJN, ExecutionMode::NON_PREEMPTIVE, 4);
        sched.admitInitialProcess(table[1]);
        sched.admitInitialProcess(table[2]);
        sched.admitInitialProcess(table[3]);
        sched.lockBatch();
        assert(sched.selectNext(table) == 2);
        assert(sched.selectNext(table) == 3);
        assert(sched.selectNext(table) == 1);
    }

    // 4. Priority (menor número = maior prioridade) + Preempção vs Não Preemptivo
    {
        std::unordered_map<int, PCB> table = {
            {1, makePcb(1, 8, 20)},
            {2, makePcb(2, 1, 20)},
            {3, makePcb(3, 4, 20)}
        };
        Scheduler schedNP(SchedulingPolicy::PRIORITY, ExecutionMode::NON_PREEMPTIVE, 4);
        schedNP.admitInitialProcess(table[1]);
        schedNP.admitInitialProcess(table[2]);
        schedNP.admitInitialProcess(table[3]);
        schedNP.lockBatch();
        assert(!schedNP.shouldPreempt(table[1], 100, table));
        assert(schedNP.selectNext(table) == 2);
        assert(schedNP.selectNext(table) == 3);
        assert(schedNP.selectNext(table) == 1);

        Scheduler schedP(SchedulingPolicy::PRIORITY, ExecutionMode::PREEMPTIVE, 4);
        schedP.admitInitialProcess(table[2]); // Prio 1 na fila
        schedP.lockBatch();
        assert(schedP.shouldPreempt(table[1], 1, table)); // Prio 8 preemptado por Prio 1
    }

    // 5. Round Robin (preempção por quantum)
    {
        std::unordered_map<int, PCB> table = {
            {1, makePcb(1, 5, 20)},
            {2, makePcb(2, 5, 20)}
        };
        Scheduler schedRR(SchedulingPolicy::RR, ExecutionMode::PREEMPTIVE, 4);
        schedRR.admitInitialProcess(table[1]);
        schedRR.admitInitialProcess(table[2]);
        schedRR.lockBatch();
        int first = schedRR.selectNext(table);
        assert(first == 1);
        assert(!schedRR.shouldPreempt(table[1], 3, table));
        assert(schedRR.shouldPreempt(table[1], 4, table));
        schedRR.requeuePreempted(table[1]);
        assert(schedRR.selectNext(table) == 2);
        assert(schedRR.selectNext(table) == 1);
    }

    std::cout << "[OK] test_scheduler passou em todas as assercoes.\n";
    return 0;
}

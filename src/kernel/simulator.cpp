#include "simulator.hpp"

#include <algorithm>
#include <iostream>
#include <stdexcept>

MulticoreSimulator::MulticoreSimulator(const SimulationConfig& cfg)
    : config(cfg),
      mmu(cfg.physicalFrames, cfg.memPolicy),
      scheduler(cfg.schedPolicy, cfg.execMode, cfg.quantum) {
    if (config.numCores == 0) {
        config.numCores = 1;
    }
    cores.reserve(config.numCores);
    for (uint32_t i = 0; i < config.numCores; ++i) {
        cores.emplace_back(i);
    }
}

void MulticoreSimulator::loadBatchFromFiles(const std::vector<std::string>& jobFiles) {
    std::vector<JobProgram> programs;
    programs.reserve(jobFiles.size());
    for (const auto& path : jobFiles) {
        JobProgram prog;
        if (!JobParser::parseFile(path, prog)) {
            throw std::runtime_error("MulticoreSimulator::loadBatchFromFiles - Falha ao ler job: " + path);
        }
        programs.push_back(std::move(prog));
    }
    loadBatchFromPrograms(programs);
}

void MulticoreSimulator::loadBatchFromPrograms(const std::vector<JobProgram>& programs) {
    mmu.reset();
    scheduler.reset();
    processTable.clear();
    pidOrder.clear();
    globalCycle = 0;

    for (auto& core : cores) {
        core.reset();
    }

    int nextPid = 1;
    for (const auto& prog : programs) {
        PCB pcb;
        pcb.pid            = nextPid++;
        pcb.name           = prog.name.empty() ? ("job_" + std::to_string(pcb.pid)) : prog.name;
        pcb.priority       = prog.priority;
        pcb.estimatedBurst = (prog.estimatedBurst > 0)
                                 ? prog.estimatedBurst
                                 : static_cast<uint32_t>(std::max<size_t>(1, prog.instructions.size()));
        pcb.remainingBurst = pcb.estimatedBurst;
        pcb.arrivalCycle   = 0;
        pcb.context.PC     = arch::OS_RESERVED_MEM;
        pcb.context.IR     = 0;
        pcb.context.R.fill(0);

        mmu.loadProcessImage(pcb.pid, prog.instructions, prog.variables);
        processTable.emplace(pcb.pid, pcb);
        pidOrder.push_back(pcb.pid);
        scheduler.admitInitialProcess(processTable.at(pcb.pid));
    }

    // Trava estritamente a entrada de novos processos durante a execução do lote
    scheduler.lockBatch();
}

void MulticoreSimulator::admitProcessAfterStart(const JobProgram& prog) {
    PCB dummy;
    dummy.pid  = static_cast<int>(pidOrder.size()) + 1;
    dummy.name = prog.name;
    scheduler.admitInitialProcess(dummy); // Lança std::logic_error se batchLocked == true
}

SimulationReport MulticoreSimulator::run() {
    const size_t totalJobs = pidOrder.size();
    if (totalJobs == 0) {
        return buildReport();
    }

    size_t completedCount = 0;
    globalCycle = 0;

    while (completedCount < totalJobs) {
        // --------------------------------------------------------------------
        // Fase 1: Despacho de processos prontos para núcleos livres
        // --------------------------------------------------------------------
        for (uint32_t c = 0; c < config.numCores; ++c) {
            CPUCore& core = cores[c];
            if (core.isIdle() && !core.isInContextSwitch() && scheduler.hasReadyProcess()) {
                int nextPid = scheduler.selectNext(processTable);
                if (nextPid != -1) {
                    PCB& pcb = processTable.at(nextPid);
                    bool applySwitchPenalty = (pcb.hasStarted || core.getMetrics().processesServed > 0);
                    pcb.state      = ProcessState::RUNNING;
                    pcb.lastCoreId = static_cast<int>(c);
                    if (!pcb.hasStarted) {
                        pcb.hasStarted      = true;
                        pcb.firstStartCycle = globalCycle;
                    }
                    core.loadProcess(nextPid, pcb.context, applySwitchPenalty);

                    if (config.verbose) {
                        std::cout << "[t=" << globalCycle << "] Core " << c
                                  << " <- Dispatch PID " << nextPid << " (" << pcb.name << ")\n";
                    }
                }
            }
        }

        // --------------------------------------------------------------------
        // Fase 2: Execução de 1 ciclo de clock em cada núcleo
        // --------------------------------------------------------------------
        for (uint32_t c = 0; c < config.numCores; ++c) {
            CPUCore& core = cores[c];

            if (core.isInContextSwitch()) {
                core.tickContextSwitch();
                continue;
            }

            if (core.isInIOStall()) {
                core.tickIOStall();
                int stalledPid = core.getCurrentPid();
                if (stalledPid != -1) {
                    processTable.at(stalledPid).ioStallCycles++;
                }
                continue;
            }

            if (core.isIdle()) {
                core.tickIdle();
                continue;
            }

            int pid = core.getCurrentPid();
            PCB& pcb = processTable.at(pid);

            if (pcb.executedInstructions >= arch::MAX_INSTRUCTIONS_PER_PROCESS) {
                pcb.context      = core.unloadProcess(false);
                pcb.state        = ProcessState::ERROR;
                pcb.finishCycle  = globalCycle + 1;
                pcb.errorMessage = "Limite maximo de instrucoes excedido sem HALT";
                mmu.releaseProcessFrames(pid);
                completedCount++;
                continue;
            }

            try {
                StepResult stepRes = core.executeStep(mmu, globalCycle);
                pcb.executedInstructions++;
                pcb.cpuCycles++;
                pcb.memoryAccesses += stepRes.memoryAccesses;
                pcb.pageFaults     += stepRes.pageFaults;
                if (pcb.remainingBurst > 1) {
                    pcb.remainingBurst--;
                }

                if (stepRes.halted) {
                    pcb.context     = core.unloadProcess(false);
                    pcb.state       = ProcessState::TERMINATED;
                    pcb.finishCycle = globalCycle + 1;
                    mmu.releaseProcessFrames(pid);
                    completedCount++;

                    if (config.verbose) {
                        std::cout << "[t=" << globalCycle << "] Core " << c
                                  << " -> HALT PID " << pid << " (" << pcb.name << ")\n";
                    }
                } else if (scheduler.shouldPreempt(pcb, core.getQuantumUsed(), processTable)) {
                    // Preempção: salva contexto no PCB e devolve processo à fila de prontos
                    pcb.context = core.unloadProcess(true);
                    pcb.contextSwitches++;
                    scheduler.requeuePreempted(pcb);

                    if (config.verbose) {
                        std::cout << "[t=" << globalCycle << "] Core " << c
                                  << " -> Preempt PID " << pid << " (quantum="
                                  << config.quantum << ")\n";
                    }
                }
            } catch (const std::exception& e) {
                // Interrupção de hardware (ex.: SEGFAULT ou opcode inválido)
                pcb.context      = core.unloadProcess(false);
                pcb.state        = ProcessState::ERROR;
                pcb.finishCycle  = globalCycle + 1;
                pcb.errorMessage = e.what();
                mmu.releaseProcessFrames(pid);
                completedCount++;

                if (config.verbose) {
                    std::cout << "[t=" << globalCycle << "] Core " << c
                              << " -> HARDWARE INTERRUPT PID " << pid << ": " << e.what() << "\n";
                }
            }
        }

        // --------------------------------------------------------------------
        // Fase 3: Contabilização exata do tempo de espera na fila READY
        // --------------------------------------------------------------------
        for (int readyPid : scheduler.getReadyQueue()) {
            processTable.at(readyPid).waitingCycles++;
        }

        globalCycle++;
    }

    return buildReport();
}

SimulationReport MulticoreSimulator::buildReport() const {
    SimulationReport r;
    r.numCores       = config.numCores;
    r.schedPolicy    = config.schedPolicy;
    r.execMode       = config.execMode;
    r.quantum        = config.quantum;
    r.memPolicy      = config.memPolicy;
    r.physicalFrames = config.physicalFrames;
    r.totalJobs      = pidOrder.size();
    r.makespanCycles = globalCycle;
    r.memoryStats    = mmu.getStats();

    double sumWaiting    = 0.0;
    double sumTurnaround = 0.0;
    double sumResponse   = 0.0;

    r.processes.reserve(pidOrder.size());
    for (int pid : pidOrder) {
        const PCB& pcb = processTable.at(pid);
        r.processes.push_back(pcb);
        sumWaiting    += static_cast<double>(pcb.waitingCycles);
        sumTurnaround += static_cast<double>(pcb.turnaroundCycles());
        sumResponse   += static_cast<double>(pcb.responseCycles());
        r.totalInstructions += pcb.executedInstructions;
    }

    if (!pidOrder.empty()) {
        double nJobs = static_cast<double>(pidOrder.size());
        r.avgWaitingTime    = sumWaiting / nJobs;
        r.avgTurnaroundTime = sumTurnaround / nJobs;
        r.avgResponseTime   = sumResponse / nJobs;
    }

    uint64_t sumBusy = 0;
    r.coreMetrics.reserve(cores.size());
    r.perCoreEfficiencyPercent.reserve(cores.size());
    for (const auto& core : cores) {
        const CoreMetrics& cm = core.getMetrics();
        r.coreMetrics.push_back(cm);
        sumBusy += cm.busyCycles;
        r.totalContextSwitches += cm.contextSwitches;
        double eff = (r.makespanCycles > 0)
                         ? (static_cast<double>(cm.busyCycles) / static_cast<double>(r.makespanCycles)) * 100.0
                         : 0.0;
        r.perCoreEfficiencyPercent.push_back(eff);
    }

    if (r.makespanCycles > 0 && r.numCores > 0) {
        r.avgCpuUtilizationPercent =
            (static_cast<double>(sumBusy) /
             (static_cast<double>(r.numCores) * static_cast<double>(r.makespanCycles))) * 100.0;
        r.globalThroughputJobsPer1kCycles =
            (static_cast<double>(r.totalJobs) * 1000.0) / static_cast<double>(r.makespanCycles);
        r.globalIPC =
            static_cast<double>(r.totalInstructions) / static_cast<double>(r.makespanCycles);
    }

    return r;
}

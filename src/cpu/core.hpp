#ifndef CORE_HPP
#define CORE_HPP

#include "control/control_unit.hpp"
#include "registers/register_bank.hpp"
#include "ula/ula.hpp"
#include "../memory/memory_manager.hpp"
#include <cstdint>

/**
 * ============================================================================
 * @file core.hpp
 * @brief Representação de um núcleo de processamento (CPUCore) na arquitetura multicore.
 * ============================================================================
 * Cada núcleo possui seu próprio Banco de Registradores, ULA e Unidade de Controle,
 * mas compartilha a mesma Memória Principal Unificada (MemoryManager) com os demais
 * núcleos do processador.
 */

struct CoreMetrics {
    uint32_t coreId               = 0;
    uint64_t busyCycles           = 0; ///< Ciclos úteis executando instruções
    uint64_t idleCycles           = 0; ///< Ciclos ociosos (sem processo pronto)
    uint64_t contextSwitchCycles  = 0; ///< Ciclos gastos em overhead de troca de contexto
    uint64_t ioStallCycles        = 0; ///< Ciclos aguardando resolução de page/block fault
    uint64_t instructionsExecuted = 0; ///< Total de instruções executadas neste núcleo
    uint64_t contextSwitches      = 0; ///< Total de trocas de contexto neste núcleo
    uint64_t processesServed      = 0; ///< Quantidade de despachos realizados neste núcleo
};

class CPUCore {
private:
    uint32_t coreId;
    RegisterBank regBank;
    ULA ula;
    ControlUnit controlUnit;

    int currentPid                    = -1; ///< -1 indica núcleo livre
    uint32_t quantumUsed              = 0;  ///< Instruções executadas no quantum atual
    uint32_t contextSwitchRemaining   = 0;  ///< Ciclos restantes de overhead de troca de contexto
    uint32_t ioStallRemaining         = 0;  ///< Ciclos restantes aguardando I/O de disco (page fault)

    CoreMetrics metrics;

public:
    explicit CPUCore(uint32_t id = 0);

    void reset();

    uint32_t getId() const noexcept { return coreId; }
    int getCurrentPid() const noexcept { return currentPid; }
    bool isIdle() const noexcept { return currentPid == -1; }
    bool isInContextSwitch() const noexcept { return contextSwitchRemaining > 0; }
    bool isInIOStall() const noexcept { return ioStallRemaining > 0; }

    /** Carrega o contexto de um processo no núcleo e inicia sua fatia de execução. */
    void loadProcess(int pid, const CPUContext& ctx, bool applySwitchPenalty);

    /** Salva o contexto atual do núcleo e libera-o (usado na preempção ou término). */
    CPUContext unloadProcess(bool countContextSwitch);

    /** Executa um ciclo de instrução para o processo atualmente alocado ao núcleo. */
    StepResult executeStep(MemoryManager& mmu, uint64_t currentCycle);

    // Controle de stalls / quantum / métricas
    void tickContextSwitch() noexcept;
    void tickIOStall() noexcept;
    void tickIdle() noexcept;
    void addIOStall(uint32_t cycles) noexcept;
    uint32_t getQuantumUsed() const noexcept { return quantumUsed; }
    void resetQuantumUsed() noexcept { quantumUsed = 0; }

    const CoreMetrics& getMetrics() const noexcept { return metrics; }
    const RegisterBank& getRegisterBank() const noexcept { return regBank; }
    RegisterBank& getRegisterBank() noexcept { return regBank; }
};

#endif // CORE_HPP

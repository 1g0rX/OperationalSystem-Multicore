#ifndef CONTROL_UNIT_HPP
#define CONTROL_UNIT_HPP

#include "../../defines.hpp"
#include "../../memory/memory_manager.hpp"
#include "../registers/register_bank.hpp"
#include "../ula/ula.hpp"
#include <cstdint>

/**
 * ============================================================================
 * @file control_unit.hpp
 * @brief Unidade de Controle (UC) da CPU RISC 16-bits integrada à MMU.
 * ============================================================================
 * Layout de bits da instrução de 16 bits (compatível com o baseline):
 *   Tipo R (ADD/SUB/AND/OR): [15:12] opcode | [11:8] regDest | [7:4] regF1 | [3:0] regF2
 *   Tipo I (LOAD/STORE/BEQ): [15:12] opcode | [11:8] regDest | [7:0] endereco (relativo a 0x0200)
 *   Tipo J (JUMP):           [15:12] opcode | [11:0] enderecoJump (relativo a 0x0200)
 *   Sistema (HALT):          [15:12] 0xF
 */

struct DecodedInstruction {
    uint16_t opcode       = 0;
    uint16_t regDest      = 0;
    uint16_t regF1        = 0;
    uint16_t regF2        = 0;
    uint16_t endereco     = 0;
    uint16_t enderecoJump = 0;
};

struct StepResult {
    bool halted             = false;
    uint16_t instruction    = 0;
    uint32_t memoryCycles   = 0; ///< Total de ciclos de memória (RAM + penalidade de faults)
    uint32_t faultCycles    = 0; ///< Ciclos extras de I/O devidos a page/block faults
    uint32_t memoryAccesses = 0; ///< Quantidade de acessos à MMU nesta instrução (1 ou 2)
    uint32_t pageFaults     = 0; ///< Quantidade de faults ocorridos nesta instrução
};

class ControlUnit {
private:
    bool haltStatus = false;

    void dispatchALU(RegisterBank& regBank, ULA& ula,
                     uint16_t opcode, uint16_t regDest,
                     uint16_t regF1, uint16_t regF2);

public:
    ControlUnit() = default;

    void reset() noexcept { haltStatus = false; }
    bool isHalted() const noexcept { return haltStatus; }

    DecodedInstruction decode(uint16_t IR) const noexcept;

    /**
     * @brief Executa um ciclo completo Fetch -> Decode -> Execute para o processo `pid`.
     * Todo acesso à memória passa pela MMU unificada (MemoryManager).
     */
    StepResult step(int pid, RegisterBank& regBank, ULA& ula,
                    MemoryManager& mmu, uint64_t currentCycle);
};

#endif // CONTROL_UNIT_HPP

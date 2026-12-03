#ifndef REGISTER_BANK_HPP
#define REGISTER_BANK_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <ostream>
#include <vector>

/**
 * ============================================================================
 * @file register_bank.hpp
 * @brief Banco de Registradores da CPU RISC 16-bits e estrutura CPUContext.
 * ============================================================================
 * Evolução direta do baseline single-core para suportar salvamento e
 * restauração rápida de contexto (Context Switch) em arquitetura multicore.
 */

struct CPUContext {
    std::array<uint16_t, 8> R{}; ///< Registradores de uso geral R0..R7 (16 bits)
    uint16_t PC = 0;             ///< Program Counter
    uint16_t IR = 0;             ///< Instruction Register
};

class RegisterBank {
public:
    static constexpr size_t NUM_REGISTERS = 8;

private:
    std::array<uint16_t, NUM_REGISTERS> R{};
    uint16_t PC = 0;
    uint16_t IR = 0;

public:
    RegisterBank();

    uint16_t read(size_t index) const;
    void write(size_t index, uint16_t value);

    uint16_t getPC() const noexcept { return PC; }
    void setPC(uint16_t address) noexcept { PC = address; }
    void incrementPC() noexcept { ++PC; }

    uint16_t getIR() const noexcept { return IR; }
    void setIR(uint16_t instruction) noexcept { IR = instruction; }

    void reset() noexcept;

    /** Captura contexto completo para salvamento no PCB. */
    CPUContext getContext() const noexcept;

    /** Restaura contexto completo a partir de um PCB. */
    void setContext(const CPUContext& ctx) noexcept;

    std::vector<uint16_t> getRegistersSnapshot() const;
    void imprimirEstado(std::ostream& out = std::cout) const;
};

#endif // REGISTER_BANK_HPP

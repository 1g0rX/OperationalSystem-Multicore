#ifndef ULA_HPP
#define ULA_HPP

#include "../../defines.hpp"
#include <cstdint>

/**
 * ============================================================================
 * @file ula.hpp
 * @brief Unidade Lógica e Aritmética (ULA) de 16 bits.
 * ============================================================================
 */

enum class ALUOperation {
    ADD,
    SUB,
    AND_OP,
    OR_OP
};

class ULA {
public:
    uint16_t A = 0;
    uint16_t B = 0;
    ALUOperation op = ALUOperation::ADD;

    int16_t result = 0;
    bool overflow  = false;

    void calculate();
    void execute(ALUOperation operation, uint16_t a, uint16_t b);
    bool executeOpcode(uint16_t opcode, uint16_t a, uint16_t b);
};

#endif // ULA_HPP

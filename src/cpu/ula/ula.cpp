#include "ula.hpp"

void ULA::calculate() {
    overflow = false;
    int32_t sA = static_cast<int16_t>(A);
    int32_t sB = static_cast<int16_t>(B);

    switch (op) {
        case ALUOperation::ADD: {
            int32_t res = sA + sB;
            if (res > 32767 || res < -32768) {
                overflow = true;
            }
            result = static_cast<int16_t>(res);
            break;
        }
        case ALUOperation::SUB: {
            int32_t res = sA - sB;
            if (res > 32767 || res < -32768) {
                overflow = true;
            }
            result = static_cast<int16_t>(res);
            break;
        }
        case ALUOperation::AND_OP:
            result = static_cast<int16_t>(A & B);
            break;
        case ALUOperation::OR_OP:
            result = static_cast<int16_t>(A | B);
            break;
    }
}

void ULA::execute(ALUOperation operation, uint16_t a, uint16_t b) {
    op = operation;
    A  = a;
    B  = b;
    calculate();
}

bool ULA::executeOpcode(uint16_t opcode, uint16_t a, uint16_t b) {
    switch (opcode) {
        case arch::OP_ADD:
            execute(ALUOperation::ADD, a, b);
            return true;
        case arch::OP_SUB:
            execute(ALUOperation::SUB, a, b);
            return true;
        case arch::OP_AND:
            execute(ALUOperation::AND_OP, a, b);
            return true;
        case arch::OP_OR:
            execute(ALUOperation::OR_OP, a, b);
            return true;
        default:
            return false;
    }
}

#include "register_bank.hpp"

#include <iomanip>
#include <stdexcept>
#include <string>

RegisterBank::RegisterBank() {
    reset();
}

uint16_t RegisterBank::read(size_t index) const {
    if (index >= NUM_REGISTERS) {
        throw std::out_of_range("RegisterBank::read - Indice invalido: " + std::to_string(index));
    }
    return R[index];
}

void RegisterBank::write(size_t index, uint16_t value) {
    if (index >= NUM_REGISTERS) {
        throw std::out_of_range("RegisterBank::write - Indice invalido: " + std::to_string(index));
    }
    R[index] = value;
}

void RegisterBank::reset() noexcept {
    R.fill(0);
    PC = 0;
    IR = 0;
}

CPUContext RegisterBank::getContext() const noexcept {
    CPUContext ctx;
    ctx.R  = R;
    ctx.PC = PC;
    ctx.IR = IR;
    return ctx;
}

void RegisterBank::setContext(const CPUContext& ctx) noexcept {
    R  = ctx.R;
    PC = ctx.PC;
    IR = ctx.IR;
}

std::vector<uint16_t> RegisterBank::getRegistersSnapshot() const {
    return std::vector<uint16_t>(R.begin(), R.end());
}

void RegisterBank::imprimirEstado(std::ostream& out) const {
    std::ios_base::fmtflags flags = out.flags();
    char fillChar = out.fill();

    out << std::hex << std::uppercase << std::setfill('0');
    out << "PC=0x" << std::setw(4) << PC
        << " IR=0x" << std::setw(4) << IR << " |";
    for (size_t i = 0; i < NUM_REGISTERS; ++i) {
        out << " R" << std::dec << i << "=0x"
            << std::hex << std::setw(4) << R[i];
    }

    out.flags(flags);
    out.fill(fillChar);
}

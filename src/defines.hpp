#ifndef DEFINES_HPP
#define DEFINES_HPP

#include <cstddef>
#include <cstdint>

/**
 * ============================================================================
 * @file defines.hpp
 * @brief Constantes arquiteturais da máquina RISC 16-bits Multicore.
 * ============================================================================
 * Mantém total compatibilidade com a ISA RISC de 16 bits do projeto baseline
 * (single-core) e expande os parâmetros para suportar:
 *  - Arquitetura multicore com n núcleos compartilhando RAM unificada;
 *  - Gerenciamento de memória no Modelo Tanenbaum com fatiamento de bits
 *    (12 bits de bloco lógico + 4 bits de deslocamento interno);
 *  - Latências realistas de acesso à RAM, falta de bloco (disco/swap) e
 *    troca de contexto.
 */

namespace arch {

// ----------------------------------------------------------------------------
// Conjunto de Instruções (ISA RISC 16-bits — compatível com o baseline)
// ----------------------------------------------------------------------------
enum Opcodes : uint16_t {
    OP_LOAD  = 0x1, ///< Carrega palavra da Memória -> Registrador
    OP_ADD   = 0x2, ///< Soma aritmética (Rd = Rf1 + Rf2)
    OP_STORE = 0x3, ///< Armazena Registrador -> Memória
    OP_SUB   = 0x4, ///< Subtração aritmética (Rd = Rf1 - Rf2)
    OP_AND   = 0x5, ///< Conjunção lógica bit a bit (Rd = Rf1 & Rf2)
    OP_OR    = 0x6, ///< Disjunção lógica bit a bit (Rd = Rf1 | Rf2)
    OP_BEQ   = 0x7, ///< Desvio condicional se Rd == Rf1
    OP_JUMP  = 0x8, ///< Salto incondicional (endereço relativo de 12 bits)
    OP_HALT  = 0xF  ///< Encerra a execução do processo
};

// ----------------------------------------------------------------------------
// Arquitetura de Palavra e Endereçamento (Modelo Tanenbaum)
// ----------------------------------------------------------------------------
/// Largura da palavra de memória e dos registradores (x = 16 bits)
constexpr uint32_t WORD_BITS = 16;

/// Espaço de endereçamento lógico por processo (2^16 = 65.536 palavras)
constexpr uint32_t LOGICAL_SPACE_WORDS = 65536;

/// Área reservada do Sistema Operacional (0x0000 a 0x01FF -> 512 palavras)
constexpr uint16_t OS_RESERVED_MEM = 0x0200;

/// Fatiamento de bits do endereço lógico de 16 bits:
///   Bits [15:4] -> Número do Bloco/Página (12 bits -> até 4.096 blocos)
///   Bits [3:0]  -> Deslocamento interno / Offset (4 bits -> 16 palavras/bloco)
constexpr uint32_t OFFSET_BITS = 4;
constexpr uint32_t BLOCK_BITS  = WORD_BITS - OFFSET_BITS; // 12 bits

constexpr uint32_t BLOCK_SIZE  = (1u << OFFSET_BITS);     // 16 palavras
constexpr uint16_t OFFSET_MASK = static_cast<uint16_t>(BLOCK_SIZE - 1u); // 0x000F
constexpr uint16_t BLOCK_MASK  = static_cast<uint16_t>((1u << BLOCK_BITS) - 1u); // 0x0FFF

// ----------------------------------------------------------------------------
// Parâmetros Padrão de Simulação e Custos Temporais (em ciclos de clock)
// ----------------------------------------------------------------------------
constexpr uint32_t DEFAULT_NUM_CORES       = 4;
constexpr uint32_t DEFAULT_PHYSICAL_FRAMES = 32;   ///< 32 quadros x 16 palavras = 512 palavras de RAM de usuário
constexpr uint32_t DEFAULT_QUANTUM         = 6;    ///< Quantum padrão em instruções por fatia de tempo

constexpr uint32_t RAM_ACCESS_CYCLES       = 1;    ///< Latência de acerto (hit) na memória principal
constexpr uint32_t DISK_FAULT_CYCLES       = 50;   ///< Penalidade de I/O em falta de bloco (mesmo valor do baseline)
constexpr uint32_t DISK_WRITEBACK_CYCLES   = 25;   ///< Penalidade adicional de write-back para bloco sujo (dirty)
constexpr uint32_t CONTEXT_SWITCH_CYCLES   = 2;    ///< Custo de salvamento/restauração de contexto (PCB)

/// Limite de segurança por processo para evitar laços infinitos no lote
constexpr uint32_t MAX_INSTRUCTIONS_PER_PROCESS = 200000;

} // namespace arch

#endif // DEFINES_HPP

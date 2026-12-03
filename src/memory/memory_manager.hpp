#ifndef MEMORY_MANAGER_HPP
#define MEMORY_MANAGER_HPP

#include "../defines.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

/**
 * ============================================================================
 * @file memory_manager.hpp
 * @brief Gerenciador de Memória Unificada (Modelo Tanenbaum) com Fatiamento de Bits.
 * ============================================================================
 * Implementa:
 *  - Palavras de 16 bits (uint16_t) em memória principal unificada compartilhada
 *    por todos os n núcleos da arquitetura multicore;
 *  - Endereçamento lógico fatiado:
 *      [15:4] -> Número do Bloco/Página (12 bits)
 *      [3:0]  -> Deslocamento interno / Offset (4 bits, 16 palavras/bloco)
 *  - Proteção de memória contra acessos à área reservada do SO (< 0x0200);
 *  - Tabela de blocos por processo (isolamento entre espaços de endereçamento);
 *  - Disco/Swap simulado (backing store) com bit de modificação (dirty bit)
 *    e políticas clássicas de substituição: FIFO e LRU.
 */

enum class ReplacementPolicy {
    FIFO, ///< First-In, First-Out (substitui o bloco mais antigo na RAM)
    LRU   ///< Least Recently Used (substitui o bloco menos recentemente usado)
};

inline std::string replacementPolicyToString(ReplacementPolicy p) {
    return (p == ReplacementPolicy::FIFO) ? "FIFO" : "LRU";
}

struct LogicalAddressParts {
    uint16_t blockNumber = 0; ///< Bits [15:4]
    uint16_t offset      = 0; ///< Bits [3:0]
};

struct MemoryAccessResult {
    uint16_t value             = 0;
    bool hit                   = false;
    bool evictionOccurred      = false;
    bool writeBackOccurred     = false;
    uint32_t cycleCost         = 0;
    uint32_t physicalAddress   = 0;
    uint16_t blockNumber       = 0;
    uint16_t offset            = 0;
};

struct FrameEntry {
    bool occupied          = false;
    int ownerPid           = -1;
    uint16_t logicalBlock  = 0;
    uint64_t loadedAtCycle = 0;
    uint64_t lastUsedCycle = 0;
    bool dirty             = false;
};

struct PageTableEntry {
    bool present      = false;
    size_t frameIndex = 0;
};

struct MemoryStats {
    uint64_t totalAccesses     = 0;
    uint64_t reads             = 0;
    uint64_t writes            = 0;
    uint64_t hits              = 0;
    uint64_t faults            = 0;
    uint64_t evictions         = 0;
    uint64_t writeBacks        = 0;
    uint64_t totalMemoryCycles = 0;

    double hitRatioPercent() const {
        if (totalAccesses == 0) return 0.0;
        return (static_cast<double>(hits) / static_cast<double>(totalAccesses)) * 100.0;
    }
};

class MemoryManager {
public:
    using BlockData = std::array<uint16_t, arch::BLOCK_SIZE>;

private:
    size_t numFrames;
    ReplacementPolicy policy;

    /// Memória principal física unificada (compartilhada entre todos os núcleos)
    std::vector<uint16_t> physicalRAM;

    /// Metadados de cada quadro físico
    std::vector<FrameEntry> frames;

    /// Fila auxiliar para política FIFO (índices de quadros em ordem de carga)
    std::deque<size_t> fifoQueue;

    /// Tabela de blocos por PID: pageTables[pid][blockNumber] -> PageTableEntry
    std::unordered_map<int, std::unordered_map<uint16_t, PageTableEntry>> pageTables;

    /// Disco simulado (backing store / swap): backingStore[pid][blockNumber] -> 16 palavras
    std::unordered_map<int, std::unordered_map<uint16_t, BlockData>> backingStore;

    /// Contador monotônico interno para desempate determinístico dentro do mesmo ciclo
    uint64_t accessSequence = 0;

    MemoryStats stats;

    /** Valida se o endereço lógico está fora da área reservada do SO. */
    void validateLogicalAddress(uint16_t logicalAddr) const;

    /** Procura um quadro físico livre; retorna numFrames se a RAM estiver cheia. */
    size_t findFreeFrame() const;

    /** Seleciona o quadro vítima segundo a política ativa (FIFO ou LRU). */
    size_t selectVictimFrame();

    /** Carrega (com eventual substituição e write-back) um bloco lógico na RAM física. */
    size_t handlePageFault(int pid, uint16_t blockNumber, uint64_t currentCycle,
                           bool& evictionOccurred, bool& writeBackOccurred,
                           uint32_t& faultCycles);

    /** Transfere o conteúdo de um quadro físico para o disco (write-back). */
    void writeBackFrame(size_t frameIdx);

    /** Carrega o conteúdo de um bloco do disco para um quadro físico. */
    void loadBlockFromDisk(int pid, uint16_t blockNumber, size_t frameIdx);

public:
    explicit MemoryManager(size_t totalFrames = arch::DEFAULT_PHYSICAL_FRAMES,
                           ReplacementPolicy replacementPolicy = ReplacementPolicy::LRU);

    /** Reinicia toda a memória física, tabelas de blocos, disco e estatísticas. */
    void reset();

    /** Fatiamento de bits do endereço lógico (Modelo Tanenbaum: 12b bloco + 4b offset). */
    static LogicalAddressParts sliceAddress(uint16_t logicalAddr) noexcept;

    /** Reconstrói endereço físico linear a partir do quadro físico e deslocamento. */
    static uint32_t composePhysicalAddress(size_t frameIndex, uint16_t offset) noexcept;

    /**
     * @brief Carrega a imagem de um processo (instruções + seção .data) no disco simulado.
     * Os blocos são trazidos à RAM principal sob demanda (demand paging/blocking).
     */
    void loadProcessImage(int pid,
                          const std::vector<uint16_t>& instructions,
                          const std::vector<std::pair<uint16_t, uint16_t>>& variables);

    /** Lê uma palavra de 16 bits traduzindo o endereço lógico do processo `pid`. */
    MemoryAccessResult readWord(int pid, uint16_t logicalAddr, uint64_t currentCycle);

    /** Escreve uma palavra de 16 bits traduzindo o endereço lógico do processo `pid`. */
    MemoryAccessResult writeWord(int pid, uint16_t logicalAddr, uint16_t value, uint64_t currentCycle);

    /** Libera quadros físicos de um processo finalizado (preservando dados finais no backing store). */
    void releaseProcessFrames(int pid);

    /** Inspeção somente leitura (não altera estatísticas nem LRU/FIFO). */
    uint16_t inspectWord(int pid, uint16_t logicalAddr) const;

    // Getters de configuração e telemetria
    size_t getNumFrames() const noexcept { return numFrames; }
    size_t getTotalWords() const noexcept { return physicalRAM.size(); }
    ReplacementPolicy getPolicy() const noexcept { return policy; }
    const MemoryStats& getStats() const noexcept { return stats; }
    const std::vector<FrameEntry>& getFrames() const noexcept { return frames; }
};

#endif // MEMORY_MANAGER_HPP

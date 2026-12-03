#include "../src/memory/memory_manager.hpp"

#include <cassert>
#include <iostream>
#include <stdexcept>

int main() {
    // 1. Fatiamento de bits (12b bloco + 4b deslocamento)
    {
        auto p1 = MemoryManager::sliceAddress(0x020A);
        assert(p1.blockNumber == 0x020 && p1.offset == 0x000A);

        auto p2 = MemoryManager::sliceAddress(0x1234);
        assert(p2.blockNumber == 0x123 && p2.offset == 0x0004);

        auto p3 = MemoryManager::sliceAddress(0xFFFF);
        assert(p3.blockNumber == 0xFFF && p3.offset == 0x000F);
    }

    // 2. Proteção da área reservada do SO (< 0x0200)
    {
        MemoryManager mmu(4, ReplacementPolicy::FIFO);
        bool segfaultRead = false;
        try { mmu.readWord(1, 0x0000, 0); } catch (const std::runtime_error&) { segfaultRead = true; }
        assert(segfaultRead);

        bool segfaultWrite = false;
        try { mmu.writeWord(1, 0x01FF, 42, 1); } catch (const std::runtime_error&) { segfaultWrite = true; }
        assert(segfaultWrite);
    }

    // 3. Isolamento entre processos na RAM unificada
    {
        MemoryManager mmu(4, ReplacementPolicy::LRU);
        mmu.writeWord(1, 0x0205, 0x1111, 1);
        mmu.writeWord(2, 0x0205, 0x2222, 2);
        assert(mmu.readWord(1, 0x0205, 3).value == 0x1111);
        assert(mmu.readWord(2, 0x0205, 4).value == 0x2222);
    }

    // 4. Diferença clássica FIFO vs LRU em 3 quadros: sequência B0, B1, B2, B0, B3, B0
    {
        const uint16_t B0 = 0x0200; // bloco 0x20
        const uint16_t B1 = 0x0210; // bloco 0x21
        const uint16_t B2 = 0x0220; // bloco 0x22
        const uint16_t B3 = 0x0230; // bloco 0x23

        MemoryManager fifoMmu(3, ReplacementPolicy::FIFO);
        fifoMmu.readWord(1, B0, 1); // fault (carrega B0)
        fifoMmu.readWord(1, B1, 2); // fault (carrega B1)
        fifoMmu.readWord(1, B2, 3); // fault (carrega B2)
        assert(fifoMmu.readWord(1, B0, 4).hit); // hit em B0
        fifoMmu.readWord(1, B3, 5); // fault -> FIFO remove B0 (mais antigo!)
        auto rFifo = fifoMmu.readWord(1, B0, 6);
        assert(!rFifo.hit); // B0 foi removido no FIFO -> 5 faults no total
        assert(fifoMmu.getStats().faults == 5);

        MemoryManager lruMmu(3, ReplacementPolicy::LRU);
        lruMmu.readWord(1, B0, 1); // fault
        lruMmu.readWord(1, B1, 2); // fault
        lruMmu.readWord(1, B2, 3); // fault
        assert(lruMmu.readWord(1, B0, 4).hit); // hit -> renova timestamp de B0!
        lruMmu.readWord(1, B3, 5); // fault -> LRU remove B1 (menos recente), mantém B0!
        auto rLru = lruMmu.readWord(1, B0, 6);
        assert(rLru.hit); // B0 continua na RAM no LRU -> apenas 4 faults!
        assert(lruMmu.getStats().faults == 4);
    }

    // 5. Write-back (dirty bit) preservando dados modificados após substituição
    {
        MemoryManager mmu(2, ReplacementPolicy::FIFO);
        mmu.writeWord(1, 0x0201, 0xBEEF, 1); // bloco 0x20 (dirty)
        mmu.readWord(1, 0x0210, 2);          // bloco 0x21
        auto ev = mmu.readWord(1, 0x0220, 3); // bloco 0x22 -> expulsa 0x20 com write-back!
        assert(ev.evictionOccurred && ev.writeBackOccurred);
        assert(mmu.getStats().writeBacks == 1);
        auto reloaded = mmu.readWord(1, 0x0201, 4); // recarrega 0x20 do disco
        assert(!reloaded.hit && reloaded.value == 0xBEEF);
    }

    std::cout << "[OK] test_memory passou em todas as assercoes.\n";
    return 0;
}

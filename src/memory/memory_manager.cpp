#include "memory_manager.hpp"

#include <algorithm>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>

MemoryManager::MemoryManager(size_t totalFrames, ReplacementPolicy replacementPolicy)
    : numFrames(totalFrames == 0 ? 1 : totalFrames),
      policy(replacementPolicy),
      physicalRAM(this->numFrames * arch::BLOCK_SIZE, 0),
      frames(this->numFrames) {}

void MemoryManager::reset() {
    std::fill(physicalRAM.begin(), physicalRAM.end(), 0);
    for (auto& f : frames) {
        f = FrameEntry{};
    }
    fifoQueue.clear();
    pageTables.clear();
    backingStore.clear();
    accessSequence = 0;
    stats = MemoryStats{};
}

LogicalAddressParts MemoryManager::sliceAddress(uint16_t logicalAddr) noexcept {
    LogicalAddressParts parts;
    parts.blockNumber = static_cast<uint16_t>((logicalAddr >> arch::OFFSET_BITS) & arch::BLOCK_MASK);
    parts.offset      = static_cast<uint16_t>(logicalAddr & arch::OFFSET_MASK);
    return parts;
}

uint32_t MemoryManager::composePhysicalAddress(size_t frameIndex, uint16_t offset) noexcept {
    return static_cast<uint32_t>((frameIndex << arch::OFFSET_BITS) | (offset & arch::OFFSET_MASK));
}

void MemoryManager::validateLogicalAddress(uint16_t logicalAddr) const {
    if (logicalAddr < arch::OS_RESERVED_MEM) {
        std::ostringstream oss;
        oss << "SEGFAULT: Tentativa de acesso a area protegida do SO (0x"
            << std::hex << std::uppercase << std::setw(4) << std::setfill('0')
            << logicalAddr << " < 0x" << std::setw(4) << arch::OS_RESERVED_MEM << ")";
        throw std::runtime_error(oss.str());
    }
}

void MemoryManager::loadProcessImage(
    int pid,
    const std::vector<uint16_t>& instructions,
    const std::vector<std::pair<uint16_t, uint16_t>>& variables) {

    auto& procDisk = backingStore[pid];
    procDisk.clear();
    pageTables[pid].clear();

    // Mapeia instruções a partir do endereço lógico base do usuário (0x0200)
    for (size_t i = 0; i < instructions.size(); ++i) {
        uint32_t logical = static_cast<uint32_t>(arch::OS_RESERVED_MEM) + static_cast<uint32_t>(i);
        if (logical >= arch::LOGICAL_SPACE_WORDS) {
            throw std::runtime_error("MemoryManager::loadProcessImage - Programa excede o espaco logico de 16 bits");
        }
        LogicalAddressParts parts = sliceAddress(static_cast<uint16_t>(logical));
        auto it = procDisk.find(parts.blockNumber);
        if (it == procDisk.end()) {
            BlockData zeroBlock{};
            zeroBlock.fill(0);
            it = procDisk.emplace(parts.blockNumber, zeroBlock).first;
        }
        it->second[parts.offset] = instructions[i];
    }

    // Mapeia seção .data nos endereços relativos à base do usuário (0x0200 + offset)
    for (const auto& kv : variables) {
        uint32_t logical = static_cast<uint32_t>(arch::OS_RESERVED_MEM) + static_cast<uint32_t>(kv.first);
        if (logical >= arch::LOGICAL_SPACE_WORDS) {
            throw std::runtime_error("MemoryManager::loadProcessImage - Variavel excede o espaco logico de 16 bits");
        }
        LogicalAddressParts parts = sliceAddress(static_cast<uint16_t>(logical));
        auto it = procDisk.find(parts.blockNumber);
        if (it == procDisk.end()) {
            BlockData zeroBlock{};
            zeroBlock.fill(0);
            it = procDisk.emplace(parts.blockNumber, zeroBlock).first;
        }
        it->second[parts.offset] = kv.second;
    }
}

size_t MemoryManager::findFreeFrame() const {
    for (size_t i = 0; i < numFrames; ++i) {
        if (!frames[i].occupied) {
            return i;
        }
    }
    return numFrames;
}

size_t MemoryManager::selectVictimFrame() {
    if (policy == ReplacementPolicy::FIFO) {
        // Descarta entradas que eventualmente foram liberadas por processos finalizados
        while (!fifoQueue.empty()) {
            size_t candidate = fifoQueue.front();
            fifoQueue.pop_front();
            if (frames[candidate].occupied) {
                return candidate;
            }
        }
        // Fallback determinístico caso a fila estivesse vazia
        size_t victim = 0;
        uint64_t oldestLoad = std::numeric_limits<uint64_t>::max();
        for (size_t i = 0; i < numFrames; ++i) {
            if (frames[i].occupied && frames[i].loadedAtCycle < oldestLoad) {
                oldestLoad = frames[i].loadedAtCycle;
                victim = i;
            }
        }
        return victim;
    }

    // Política LRU: escolhe o quadro ocupado com menor timestamp de último uso
    size_t victim = 0;
    uint64_t leastRecent = std::numeric_limits<uint64_t>::max();
    uint64_t oldestLoad  = std::numeric_limits<uint64_t>::max();
    for (size_t i = 0; i < numFrames; ++i) {
        if (!frames[i].occupied) continue;
        if (frames[i].lastUsedCycle < leastRecent ||
            (frames[i].lastUsedCycle == leastRecent && frames[i].loadedAtCycle < oldestLoad)) {
            leastRecent = frames[i].lastUsedCycle;
            oldestLoad  = frames[i].loadedAtCycle;
            victim      = i;
        }
    }
    return victim;
}

void MemoryManager::writeBackFrame(size_t frameIdx) {
    const FrameEntry& f = frames[frameIdx];
    auto& procDisk = backingStore[f.ownerPid];
    BlockData block{};
    size_t base = frameIdx * arch::BLOCK_SIZE;
    for (size_t off = 0; off < arch::BLOCK_SIZE; ++off) {
        block[off] = physicalRAM[base + off];
    }
    procDisk[f.logicalBlock] = block;
}

void MemoryManager::loadBlockFromDisk(int pid, uint16_t blockNumber, size_t frameIdx) {
    size_t base = frameIdx * arch::BLOCK_SIZE;
    auto procIt = backingStore.find(pid);
    if (procIt != backingStore.end()) {
        auto blkIt = procIt->second.find(blockNumber);
        if (blkIt != procIt->second.end()) {
            for (size_t off = 0; off < arch::BLOCK_SIZE; ++off) {
                physicalRAM[base + off] = blkIt->second[off];
            }
            return;
        }
    }
    // Bloco ainda não inicializado em disco -> zera o quadro (zero-fill on demand)
    for (size_t off = 0; off < arch::BLOCK_SIZE; ++off) {
        physicalRAM[base + off] = 0;
    }
}

size_t MemoryManager::handlePageFault(
    int pid, uint16_t blockNumber, uint64_t currentCycle,
    bool& evictionOccurred, bool& writeBackOccurred, uint32_t& faultCycles) {

    evictionOccurred  = false;
    writeBackOccurred = false;
    faultCycles       = arch::DISK_FAULT_CYCLES;

    size_t targetFrame = findFreeFrame();
    if (targetFrame == numFrames) {
        // Memória física unificada cheia -> aplica política de substituição (FIFO ou LRU)
        targetFrame = selectVictimFrame();
        evictionOccurred = true;
        stats.evictions++;

        FrameEntry& victim = frames[targetFrame];
        if (victim.dirty) {
            writeBackFrame(targetFrame);
            writeBackOccurred = true;
            stats.writeBacks++;
            faultCycles += arch::DISK_WRITEBACK_CYCLES;
        }

        // Invalida a entrada do bloco removido na tabela de páginas do processo dono
        auto ptIt = pageTables.find(victim.ownerPid);
        if (ptIt != pageTables.end()) {
            auto entryIt = ptIt->second.find(victim.logicalBlock);
            if (entryIt != ptIt->second.end()) {
                entryIt->second.present = false;
            }
        }
    }

    // Carrega o novo bloco do disco/swap para o quadro escolhido
    loadBlockFromDisk(pid, blockNumber, targetFrame);

    uint64_t stamp = (currentCycle << 16) | (++accessSequence & 0xFFFFu);
    frames[targetFrame].occupied      = true;
    frames[targetFrame].ownerPid      = pid;
    frames[targetFrame].logicalBlock  = blockNumber;
    frames[targetFrame].loadedAtCycle = stamp;
    frames[targetFrame].lastUsedCycle = stamp;
    frames[targetFrame].dirty         = false;

    if (policy == ReplacementPolicy::FIFO) {
        fifoQueue.push_back(targetFrame);
    }

    pageTables[pid][blockNumber] = PageTableEntry{true, targetFrame};
    return targetFrame;
}

MemoryAccessResult MemoryManager::readWord(int pid, uint16_t logicalAddr, uint64_t currentCycle) {
    validateLogicalAddress(logicalAddr);

    LogicalAddressParts parts = sliceAddress(logicalAddr);
    MemoryAccessResult res;
    res.blockNumber = parts.blockNumber;
    res.offset      = parts.offset;

    stats.totalAccesses++;
    stats.reads++;

    size_t frameIdx = 0;
    auto& pt = pageTables[pid];
    auto it = pt.find(parts.blockNumber);

    if (it != pt.end() && it->second.present) {
        // HIT na memória principal unificada
        frameIdx = it->second.frameIndex;
        res.hit = true;
        res.cycleCost = arch::RAM_ACCESS_CYCLES;
        stats.hits++;
        frames[frameIdx].lastUsedCycle = (currentCycle << 16) | (++accessSequence & 0xFFFFu);
    } else {
        // BLOCK / PAGE FAULT -> busca em disco/swap
        stats.faults++;
        uint32_t faultCycles = 0;
        frameIdx = handlePageFault(pid, parts.blockNumber, currentCycle,
                                   res.evictionOccurred, res.writeBackOccurred, faultCycles);
        res.hit = false;
        res.cycleCost = faultCycles + arch::RAM_ACCESS_CYCLES;
    }

    stats.totalMemoryCycles += res.cycleCost;
    res.physicalAddress = composePhysicalAddress(frameIdx, parts.offset);
    res.value = physicalRAM[res.physicalAddress];
    return res;
}

MemoryAccessResult MemoryManager::writeWord(int pid, uint16_t logicalAddr, uint16_t value, uint64_t currentCycle) {
    validateLogicalAddress(logicalAddr);

    LogicalAddressParts parts = sliceAddress(logicalAddr);
    MemoryAccessResult res;
    res.blockNumber = parts.blockNumber;
    res.offset      = parts.offset;
    res.value       = value;

    stats.totalAccesses++;
    stats.writes++;

    size_t frameIdx = 0;
    auto& pt = pageTables[pid];
    auto it = pt.find(parts.blockNumber);

    if (it != pt.end() && it->second.present) {
        frameIdx = it->second.frameIndex;
        res.hit = true;
        res.cycleCost = arch::RAM_ACCESS_CYCLES;
        stats.hits++;
        frames[frameIdx].lastUsedCycle = (currentCycle << 16) | (++accessSequence & 0xFFFFu);
    } else {
        stats.faults++;
        uint32_t faultCycles = 0;
        frameIdx = handlePageFault(pid, parts.blockNumber, currentCycle,
                                   res.evictionOccurred, res.writeBackOccurred, faultCycles);
        res.hit = false;
        res.cycleCost = faultCycles + arch::RAM_ACCESS_CYCLES;
    }

    stats.totalMemoryCycles += res.cycleCost;
    res.physicalAddress = composePhysicalAddress(frameIdx, parts.offset);
    physicalRAM[res.physicalAddress] = value;
    frames[frameIdx].dirty = true;
    return res;
}

void MemoryManager::releaseProcessFrames(int pid) {
    for (size_t i = 0; i < numFrames; ++i) {
        if (frames[i].occupied && frames[i].ownerPid == pid) {
            if (frames[i].dirty) {
                writeBackFrame(i);
            }
            frames[i] = FrameEntry{};
        }
    }
    auto ptIt = pageTables.find(pid);
    if (ptIt != pageTables.end()) {
        for (auto& kv : ptIt->second) {
            kv.second.present = false;
        }
    }
}

uint16_t MemoryManager::inspectWord(int pid, uint16_t logicalAddr) const {
    LogicalAddressParts parts = sliceAddress(logicalAddr);
    auto ptIt = pageTables.find(pid);
    if (ptIt != pageTables.end()) {
        auto entryIt = ptIt->second.find(parts.blockNumber);
        if (entryIt != ptIt->second.end() && entryIt->second.present) {
            uint32_t phys = composePhysicalAddress(entryIt->second.frameIndex, parts.offset);
            return physicalRAM[phys];
        }
    }
    auto diskIt = backingStore.find(pid);
    if (diskIt != backingStore.end()) {
        auto blkIt = diskIt->second.find(parts.blockNumber);
        if (blkIt != diskIt->second.end()) {
            return blkIt->second[parts.offset];
        }
    }
    return 0;
}

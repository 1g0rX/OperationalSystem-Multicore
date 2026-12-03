#ifndef JOB_PARSER_HPP
#define JOB_PARSER_HPP

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

/**
 * ============================================================================
 * @file job_parser.hpp
 * @brief Parser de programas RISC 16-bits em formato textual (.txt).
 * ============================================================================
 * Compatível com o formato do baseline (OperationalSystem) e estendido com
 * diretivas opcionais em comentários para metadados de escalonamento:
 *   // @priority <int>   (menor valor = maior prioridade; padrão = 5)
 *   // @burst <uint32>   (estimativa de instruções para SJN; padrão = tamanho do código)
 */

struct JobProgram {
    std::string filePath;
    std::string name;
    int priority            = 5;
    uint32_t estimatedBurst = 0;
    std::vector<uint16_t> instructions;
    std::vector<std::pair<uint16_t, uint16_t>> variables;
};

class JobParser {
public:
    static bool parseFile(const std::string& filePath, JobProgram& outJob);
};

#endif // JOB_PARSER_HPP

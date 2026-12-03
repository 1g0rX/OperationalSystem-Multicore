#include "job_parser.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>

namespace {

std::string trim(const std::string& s) {
    auto begin = std::find_if(s.begin(), s.end(), [](unsigned char ch) { return !std::isspace(ch); });
    auto end   = std::find_if(s.rbegin(), s.rend(), [](unsigned char ch) { return !std::isspace(ch); }).base();
    if (begin >= end) return "";
    return std::string(begin, end);
}

std::string basenameOf(const std::string& path) {
    size_t pos = path.find_last_of("/\\");
    return (pos == std::string::npos) ? path : path.substr(pos + 1);
}

} // namespace

bool JobParser::parseFile(const std::string& filePath, JobProgram& outJob) {
    std::ifstream file(filePath);
    if (!file.is_open()) {
        std::cerr << "[JobParser] Erro: nao foi possivel abrir o arquivo: " << filePath << std::endl;
        return false;
    }

    outJob = JobProgram{};
    outJob.filePath = filePath;
    outJob.name     = basenameOf(filePath);
    outJob.priority = 5;
    outJob.estimatedBurst = 0;

    std::string rawLine;
    bool inDataSection = false;
    bool explicitBurst = false;

    while (std::getline(file, rawLine)) {
        // Verifica metadados opcionais antes de remover comentários
        size_t posComment = rawLine.find("//");
        if (posComment != std::string::npos) {
            std::string comment = trim(rawLine.substr(posComment + 2));
            if (comment.rfind("@priority", 0) == 0) {
                std::istringstream iss(comment.substr(9));
                int prio = 5;
                if (iss >> prio) {
                    outJob.priority = prio;
                }
            } else if (comment.rfind("@burst", 0) == 0) {
                std::istringstream iss(comment.substr(6));
                uint32_t burst = 0;
                if (iss >> burst && burst > 0) {
                    outJob.estimatedBurst = burst;
                    explicitBurst = true;
                }
            }
            rawLine = rawLine.substr(0, posComment);
        }

        std::string line = trim(rawLine);
        if (line.empty()) {
            continue;
        }

        if (line == ".data" || line == ".DATA") {
            inDataSection = true;
            continue;
        }
        if (line == ".text" || line == ".TEXT") {
            inDataSection = false;
            continue;
        }

        if (!inDataSection) {
            try {
                uint16_t inst = static_cast<uint16_t>(std::stoul(line, nullptr, 16));
                outJob.instructions.push_back(inst);
            } catch (const std::exception&) {
                std::cerr << "[JobParser] Instrucao invalida em " << filePath << ": " << line << std::endl;
                return false;
            }
        } else {
            std::istringstream ss(line);
            std::string p1, p2;
            ss >> p1;
            try {
                if (ss >> p2) {
                    uint16_t addr = static_cast<uint16_t>(std::stoul(p1, nullptr, 16));
                    uint16_t val  = static_cast<uint16_t>(std::stoul(p2, nullptr, 16));
                    outJob.variables.emplace_back(addr, val);
                } else {
                    uint16_t val  = static_cast<uint16_t>(std::stoul(p1, nullptr, 16));
                    uint16_t addr = static_cast<uint16_t>(outJob.instructions.size() + outJob.variables.size());
                    outJob.variables.emplace_back(addr, val);
                }
            } catch (const std::exception&) {
                std::cerr << "[JobParser] Variavel invalida em " << filePath << ": " << line << std::endl;
                return false;
            }
        }
    }

    if (!explicitBurst) {
        outJob.estimatedBurst = static_cast<uint32_t>(
            outJob.instructions.empty() ? 1 : outJob.instructions.size());
    }

    return !outJob.instructions.empty();
}

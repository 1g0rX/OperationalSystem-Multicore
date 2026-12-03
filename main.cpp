#include "src/kernel/simulator.hpp"
#include "src/loader/logger.hpp"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <string>
#include <vector>

namespace {

std::string toUpper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::toupper(c); });
    return s;
}

void printHelp(const char* prog) {
    std::cout << "Uso: " << prog << " [opcoes] [arquivos_job.txt ...]\n\n"
              << "Opcoes:\n"
              << "  --cores <n>           Numero de nucleos de processamento (padrao: 4)\n"
              << "  --policy <alg>        Politica de escalonamento: fcfs | sjn | rr | priority (padrao: fcfs)\n"
              << "  --mode <modo>         Modo de execucao: non-preemptive | preemptive (padrao: non-preemptive)\n"
              << "  --quantum <q>         Quantum em instrucoes no modo preemptivo (padrao: 6)\n"
              << "  --mem-policy <alg>    Politica de substituicao de memoria: fifo | lru (padrao: lru)\n"
              << "  --frames <k>          Numero de quadros fisicos na RAM unificada (padrao: 32)\n"
              << "  --log <arquivo.log>   Caminho do arquivo de log detalhado (padrao: logs/simulacao.log)\n"
              << "  --csv <arquivo.csv>   Anexa linha de metricas em CSV para analise/graficos\n"
              << "  --tag <nome>          Rotulo do cenario no CSV (padrao: default)\n"
              << "  --verbose             Exibe eventos de despacho/preempcao no terminal\n"
              << "  --help                Exibe esta ajuda\n";
}

} // namespace

int main(int argc, char* argv[]) {
    SimulationConfig cfg;
    std::string logPath = "logs/simulacao.log";
    std::string csvPath;
    std::string scenarioTag = "default";
    std::vector<std::string> jobFiles;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            printHelp(argv[0]);
            return 0;
        } else if (arg == "--cores" && i + 1 < argc) {
            cfg.numCores = static_cast<uint32_t>(std::stoul(argv[++i]));
        } else if (arg == "--policy" && i + 1 < argc) {
            std::string p = toUpper(argv[++i]);
            if (p == "FCFS") cfg.schedPolicy = SchedulingPolicy::FCFS;
            else if (p == "SJN") cfg.schedPolicy = SchedulingPolicy::SJN;
            else if (p == "RR") cfg.schedPolicy = SchedulingPolicy::RR;
            else if (p == "PRIORITY" || p == "PRIORIDADE") cfg.schedPolicy = SchedulingPolicy::PRIORITY;
            else {
                std::cerr << "Politica de escalonamento desconhecida: " << p << "\n";
                return 1;
            }
        } else if (arg == "--mode" && i + 1 < argc) {
            std::string m = toUpper(argv[++i]);
            if (m == "PREEMPTIVE" || m == "PREEMPTIVO") cfg.execMode = ExecutionMode::PREEMPTIVE;
            else if (m == "NON-PREEMPTIVE" || m == "NON_PREEMPTIVE" || m == "NAO-PREEMPTIVO")
                cfg.execMode = ExecutionMode::NON_PREEMPTIVE;
            else {
                std::cerr << "Modo de execucao desconhecido: " << m << "\n";
                return 1;
            }
        } else if (arg == "--quantum" && i + 1 < argc) {
            cfg.quantum = static_cast<uint32_t>(std::stoul(argv[++i]));
        } else if (arg == "--mem-policy" && i + 1 < argc) {
            std::string mp = toUpper(argv[++i]);
            if (mp == "FIFO") cfg.memPolicy = ReplacementPolicy::FIFO;
            else if (mp == "LRU") cfg.memPolicy = ReplacementPolicy::LRU;
            else {
                std::cerr << "Politica de memoria desconhecida: " << mp << "\n";
                return 1;
            }
        } else if (arg == "--frames" && i + 1 < argc) {
            cfg.physicalFrames = static_cast<size_t>(std::stoull(argv[++i]));
        } else if (arg == "--log" && i + 1 < argc) {
            logPath = argv[++i];
        } else if (arg == "--csv" && i + 1 < argc) {
            csvPath = argv[++i];
        } else if (arg == "--tag" && i + 1 < argc) {
            scenarioTag = argv[++i];
        } else if (arg == "--verbose" || arg == "-v") {
            cfg.verbose = true;
        } else if (!arg.empty() && arg[0] == '-') {
            std::cerr << "Opcao desconhecida: " << arg << "\n";
            return 1;
        } else {
            jobFiles.push_back(arg);
        }
    }

    if (jobFiles.empty()) {
        jobFiles = {
            "jobs/job01_soma.txt",
            "jobs/job02_vetor.txt",
            "jobs/job03_loop.txt",
            "jobs/job04_curto_alu.txt",
            "jobs/job05_medio_loop.txt",
            "jobs/job06_longo_loop.txt",
            "jobs/job07_mem_sequencial.txt",
            "jobs/job08_mem_localidade.txt",
            "jobs/job09_mem_thrash.txt",
            "jobs/job10_prioridade_alta.txt",
            "jobs/job11_bitops_rapido.txt",
            "jobs/job12_misto_intenso.txt"
        };
    }

    try {
        MulticoreSimulator sim(cfg);
        sim.loadBatchFromFiles(jobFiles);
        SimulationReport report = sim.run();

        MetricsLogger::printSummary(report, std::cout);
        if (!logPath.empty()) {
            MetricsLogger::writeLogFile(logPath, report);
            std::cout << "Log detalhado salvo em: " << logPath << "\n";
        }
        if (!csvPath.empty()) {
            MetricsLogger::appendCsvRow(csvPath, report, scenarioTag);
        }
    } catch (const std::exception& e) {
        std::cerr << "[ERRO FATAL] " << e.what() << "\n";
        return 1;
    }

    return 0;
}

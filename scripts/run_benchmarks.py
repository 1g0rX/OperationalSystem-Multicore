#!/usr/bin/env python3
"""
Bateria experimental completa do Simulador Multicore RISC 16-bits.
Executa os 4 experimentos principais e gera logs detalhados em logs/ + CSVs consolidados.
"""

import os
import subprocess
import sys

BIN = "./simulador"
LOGS_DIR = "logs"
CSV_PATH = os.path.join(LOGS_DIR, "benchmark_results.csv")


def run_case(tag, cores, policy, mode, quantum, mem_policy, frames, log_name):
    log_path = os.path.join(LOGS_DIR, log_name)
    cmd = [
        BIN,
        "--cores", str(cores),
        "--policy", policy,
        "--mode", mode,
        "--quantum", str(quantum),
        "--mem-policy", mem_policy,
        "--frames", str(frames),
        "--log", log_path,
        "--csv", CSV_PATH,
        "--tag", tag,
    ]
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        print(f"[ERRO] Falha ao executar {tag}:\n{res.stderr}", file=sys.stderr)
        sys.exit(1)


def main():
    os.makedirs(LOGS_DIR, exist_ok=True)
    if os.path.exists(CSV_PATH):
        os.remove(CSV_PATH)

    print("==> Experimento 1: Escalabilidade Multicore vs Baseline Single-Core (n = 1, 2, 4, 8)")
    for n in [1, 2, 4, 8]:
        run_case(f"exp1_scalability_fcfs_{n}c", n, "fcfs", "non-preemptive", 6, "lru", 32, f"exp1_fcfs_{n}c.log")
        run_case(f"exp1_scalability_rr_{n}c", n, "rr", "preemptive", 6, "lru", 32, f"exp1_rr_{n}c.log")

    print("==> Experimento 2: 4 Politicas de Escalonamento (Nao Preemptivo vs Preemptivo, n = 4)")
    for policy in ["fcfs", "sjn", "rr", "priority"]:
        for mode in ["non-preemptive", "preemptive"]:
            mode_short = "np" if mode == "non-preemptive" else "p"
            run_case(f"exp2_{policy}_{mode_short}", 4, policy, mode, 6, "lru", 32, f"exp2_{policy}_{mode_short}.log")

    print("==> Experimento 3: Sensibilidade ao Quantum (RR Preemptivo, n = 4)")
    for q in [2, 4, 6, 10, 16, 32]:
        run_case(f"exp3_quantum_{q}", 4, "rr", "preemptive", q, "lru", 32, f"exp3_rr_q{q}.log")

    print("==> Experimento 4: Substituicao de Memoria FIFO vs LRU (n = 4, frames = 6..48)")
    for frames in [6, 8, 12, 16, 24, 32, 48]:
        for mp in ["fifo", "lru"]:
            run_case(f"exp4_mem_{mp}_f{frames}", 4, "rr", "preemptive", 6, mp, frames, f"exp4_{mp}_f{frames}.log")

    print(f"==> Bateria concluida! Resultados salvos em {CSV_PATH} e logs individuais em {LOGS_DIR}/")


if __name__ == "__main__":
    main()

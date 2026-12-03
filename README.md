# Simulador Multicore RISC 16-bits

![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)
![Make](https://img.shields.io/badge/Build-Make-orange.svg)

Simulador de arquitetura **RISC 16-bits Multicore**, escrito em **C++17** para o Trabalho Final de Sistemas Operacionais Modernos (DECOM-DV / CEFET-MG).

O projeto expande o simulador *single-core* anterior ([OperationalSystem](https://github.com/msjujubr/OperationalSystem)) para suportar múltiplos núcleos compartilhando uma memória principal unificada, endereçamento fatiado em bloco e deslocamento (Modelo Tanenbaum) com substituição FIFO e LRU, e quatro políticas de escalonamento (FCFS, SJN, Round Robin e Prioridade) nos modos não preemptivo e preemptivo.

## Recursos Implementados

- **Arquitetura Multicore ($n$ núcleos)**: cada `CPUCore` possui banco de registradores (`R0..R7`, `PC`, `IR`), ULA de 16 bits e unidade de controle próprios, compartilhando uma única RAM física.
- **Lote Fechado**: todos os jobs são lidos do disco antes do ciclo $t = 0$. Após a carga, `lockBatch()` bloqueia a entrada de novos processos durante a execução.
- **Memória (Modelo Tanenbaum)**:
  - Palavras de 16 bits (`uint16_t`).
  - Endereçamento lógico fatiado em 12 bits de bloco (`(addr >> 4) & 0x0FFF`) e 4 bits de deslocamento (`addr & 0x000F`, blocos de 16 palavras).
  - Área protegida do SO (`0x0000` a `0x01FF`, lançando `SEGFAULT`).
  - Tabela de blocos por processo, disco/swap com *dirty bit* (*write-back*) e substituição **FIFO** e **LRU**.
- **Escalonamento**: FCFS, SJN, Round Robin e Prioridade, nos modos **não preemptivo** e **preemptivo** (com *quantum* configurável e salvamento/restauração de `CPUContext` no `PCB`).
- **Logs e Métricas**: exporta `.log` e `.csv` com tempo médio de espera, tempo médio de retorno, tempo de resposta, utilização média da CPU, eficiência por núcleo, *throughput* global, trocas de contexto e estatísticas da MMU.

## Estrutura

```text
.
├── main.cpp           # Interface CLI
├── Makefile           # Compilação, testes e benchmarks
├── src/
│   ├── defines.hpp    # ISA RISC 16-bits, constantes de memória e latências
│   ├── cpu/           # RegisterBank, ULA, ControlUnit e CPUCore
│   ├── memory/        # MemoryManager (MMU Tanenbaum, FIFO e LRU)
│   ├── scheduler/     # PCB e Scheduler (FCFS, SJN, RR, Priority)
│   ├── kernel/        # MulticoreSimulator (laço tick-by-tick)
│   └── loader/        # JobParser e MetricsLogger (.log / .csv)
├── jobs/              # Lote de 12 programas RISC 16-bits (.txt)
├── tests/             # Testes unitários e de integração
├── scripts/           # Automação da bateria experimental (Python)
├── logs/              # Logs e CSVs gerados
└── docs/artigo/       # Artigo IEEE (main.tex e main.pdf)
```

## Compilação e Execução

Requisitos: `g++` (C++17), `make` e `python3` (para a bateria experimental).

```bash
make        # Compila o executável ./simulador
make test   # Roda todas as suítes de testes
make run    # Execução padrão (4 núcleos, RR preemptivo, q=6, LRU, 32 quadros)
make bench  # Executa os 4 experimentos e gera logs/benchmark_results.csv
make clean  # Remove arquivos de build
```

Exemplo via linha de comando:

```bash
./simulador --cores 4 --policy sjn --mode non-preemptive --mem-policy lru --frames 16 --log logs/teste.log
```

## Equipe

- Igor Moreira Lopes (`igor.moreira.lopes22@gmail.com`)
- Maria Eduarda Alves Barbosa (`mariaeduardaalvesbarbosa13@gmail.com`)
- Lorena Ávila de Souza Silva (`lorenaavila15@outlook.com`)

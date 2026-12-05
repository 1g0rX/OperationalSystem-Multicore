# OperationalSystem-Multicore

![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)
![Build](https://img.shields.io/badge/Build-GNU%20Make-orange.svg)
![Platform](https://img.shields.io/badge/Platform-Linux%20x86__64-lightgrey.svg)
![Paper](https://img.shields.io/badge/Artigo-IEEE%20Conference-green.svg)

[Português](#português) | [English](#english)

---

## Português

Simulador determinístico de uma arquitetura **RISC 16-bits Multicore**, feito em **C++17** para o Trabalho Final de **Sistemas Operacionais Modernos** (DECOM-DV / CEFET-MG).

O projeto parte do simulador *single-core* anterior ([OperationalSystem](https://github.com/msjujubr/OperationalSystem)) e expande a máquina para rodar com vários núcleos compartilhando a mesma memória principal, usando fatiamento de endereços (Modelo Tanenbaum), substituição de blocos (FIFO e LRU) e quatro políticas de escalonamento (FCFS, SJN, Round Robin e Prioridade).

### Índice

- [Conceitos e Funcionamento](#conceitos-e-funcionamento)
  - [Arquitetura Multicore RISC 16-bits](#arquitetura-multicore-risc-16-bits)
  - [Lote Fechado](#lote-fechado)
  - [Gerenciamento de Memória (Modelo Tanenbaum)](#gerenciamento-de-memória-modelo-tanenbaum)
  - [Políticas de Escalonamento e Preempção](#políticas-de-escalonamento-e-preempção)
  - [Métricas Coletadas](#métricas-coletadas)
- [Conjunto de Instruções (ISA)](#conjunto-de-instruções-isa)
- [Ambiente Testado e Requisitos](#ambiente-testado-e-requisitos)
- [Como Clonar, Compilar e Testar](#como-clonar-compilar-e-testar)
- [Parâmetros da Linha de Comando (CLI)](#parâmetros-da-linha-de-comando-cli)
- [Estrutura do Repositório](#estrutura-do-repositório)
- [Artigo Científico](#artigo-científico)
- [Equipe](#equipe)

### Conceitos e Funcionamento

#### Arquitetura Multicore RISC 16-bits

RISC (*Reduced Instruction Set Computer*) é um modelo de processador com instruções simples e de tamanho fixo. Aqui, cada instrução e cada palavra de memória ocupa 16 bits (`uint16_t`).

No trabalho anterior havia apenas uma CPU rodando um programa por vez. Nesta versão, o sistema instancia $n$ núcleos (`CPUCore`, padrão `4`). Cada núcleo tem seus próprios 8 registradores gerais (`R0` a `R7`), contador de programa (`PC`, que aponta para a próxima instrução), registrador de instrução (`IR`, que guarda a instrução atual), ULA (unidade de cálculo) e unidade de controle. Todos os núcleos compartilham a mesma memória RAM física (`MemoryManager`).

#### Lote Fechado

O simulador opera em lote (*batch*): todos os programas são lidos do disco antes do ciclo `0` e entram juntos na fila de prontos. Assim que a carga termina, o escalonador chama `lockBatch()`, que trava a entrada de novos processos. Se alguma parte do código tentar adicionar um processo com a simulação já em andamento, o programa lança `std::logic_error`. O avanço do relógio ocorre ciclo a ciclo em ordem fixa de núcleos, então repetir a mesma configuração sempre produz o mesmo resultado.

#### Gerenciamento de Memória (Modelo Tanenbaum)

Em vez de deixar cada programa acessar a RAM diretamente, todo acesso passa pela MMU (*Memory Management Unit*, implementada em `MemoryManager`), que traduz endereços lógicos para endereços físicos.

- **Fatiamento de bits**: cada endereço lógico de 16 bits é dividido em duas partes. Os 12 bits mais altos identificam o bloco (equivalente a uma página) e os 4 bits mais baixos indicam o deslocamento (*offset*) dentro do bloco:
  - `bloco = (addr >> 4) & 0x0FFF` (até 4.096 blocos por processo)
  - `offset = addr & 0x000F` (blocos de 16 palavras)
  - Exemplo: o endereço `0x021A` corresponde ao bloco `0x021` na posição `0xA` (10ª palavra do bloco).
- **Área protegida do SO**: endereços de `0x0000` a `0x01FF` são reservados ao sistema operacional. Se um programa tentar ler ou escrever nessa faixa, a MMU dispara uma falha de segmentação (`SEGFAULT`) e encerra apenas esse processo.
- **Tabela de blocos e falta de bloco (*block fault*)**: cada processo tem sua própria tabela de blocos (`PageTable`), isolando sua memória da dos outros processos. A RAM física compartilhada tem $K$ quadros (*frames*) de 16 palavras. Se o bloco pedido já está na RAM (*hit*), o acesso custa 1 ciclo. Se não está (*block fault*), ele é trazido do disco simulado com custo de 50 ciclos.
- **Substituição de blocos (FIFO e LRU)**: quando a RAM física está cheia e ocorre uma falta de bloco, a MMU precisa escolher qual quadro remover:
  - **FIFO** (*First-In, First-Out*): remove o bloco que entrou na RAM há mais tempo, sem considerar se ele ainda está sendo muito acessado.
  - **LRU** (*Least Recently Used*): remove o bloco cujo último acesso é o mais antigo, mantendo na RAM os blocos usados com mais frequência.
- ***Dirty bit* e *write-back***: quando um bloco sofre escrita (`STORE`), ele recebe uma marcação (*dirty bit*). Se esse bloco for escolhido para sair da RAM, seu conteúdo modificado é gravado de volta no disco (*write-back*, custo adicional de 25 ciclos) para não perder dados.

#### Políticas de Escalonamento e Preempção

O escalonador (`Scheduler`) decide qual processo pronto ocupa cada núcleo livre. O estado de cada processo fica guardado no **PCB** (*Process Control Block*), que armazena registradores, prioridade, tempo de espera e contadores.

- **FCFS** (*First Come, First Served*): atende os processos na ordem em que chegaram no lote.
- **SJN** (*Shortest Job Next*): escolhe o processo com menor estimativa de instruções (`burst`), reduzindo o tempo de espera de tarefas curtas. No modo preemptivo, passa a comparar o tempo restante estimado.
- **Round Robin (RR)**: distribui a CPU em fila circular usando uma fatia fixa de tempo chamada *quantum*. Quando o *quantum* acaba, o processo volta para o final da fila.
- **Prioridade**: executa primeiro quem tiver menor valor numérico de prioridade (`1` é a prioridade mais alta). Em empates, vale a ordem de chegada.

O simulador roda em dois modos:
- **Não preemptivo**: depois que um processo entra no núcleo, ele só sai quando termina (`HALT`) ou sofre erro.
- **Preemptivo**: quando o processo atinge o limite do *quantum* (ou quando aparece outro processo mais prioritário em Prioridade, ou mais curto em SJN), ocorre uma **troca de contexto** (*context switch*). O núcleo salva `R0`–`R7`, `PC` e `IR` no PCB, devolve o processo para a fila de prontos e contabiliza 2 ciclos de overhead.

#### Métricas Coletadas

Cada execução gera um arquivo `.log` e, opcionalmente, uma linha em `.csv` com:
- **Makespan**: total de ciclos desde o início até o último processo terminar.
- **Tempo médio de espera**: média de ciclos que os processos ficaram parados na fila de prontos aguardando um núcleo.
- **Tempo médio de retorno (*turnaround*)**: tempo total desde a entrada no lote (`t = 0`) até a conclusão de cada processo.
- **Tempo médio de resposta**: tempo até o processo receber a CPU pela primeira vez.
- **Eficiência por núcleo**: porcentagem de ciclos em que cada núcleo executou instruções úteis em relação ao *makespan*.
- **Utilização média da CPU**: média da eficiência entre todos os $n$ núcleos.
- **Throughput global e IPC**: taxa de conclusão do sistema em jobs por 1.000 ciclos e em instruções por ciclo (*Instructions Per Cycle*).

### Conjunto de Instruções (ISA)

| Instrução | Opcode | Descrição |
| :--- | :---: | :--- |
| `LOAD` | `0x1` | Lê uma palavra da memória (`0x0200 + addr`) para um registrador |
| `ADD` | `0x2` | Soma dois registradores (`Rd = Rf1 + Rf2`) |
| `STORE` | `0x3` | Grava o valor de um registrador na memória (`0x0200 + addr`) |
| `SUB` | `0x4` | Subtrai dois registradores (`Rd = Rf1 - Rf2`) |
| `AND` | `0x5` | Operação AND bit a bit |
| `OR` | `0x6` | Operação OR bit a bit |
| `BEQ` | `0x7` | Desvia o `PC` se `Rd == Rf1` |
| `JUMP` | `0x8` | Salto incondicional relativo a `0x0200` |
| `HALT` | `0xF` | Finaliza a execução do processo |

Os arquivos `.txt` seguem o mesmo formato do *baseline*, aceitando marcações opcionais nos comentários iniciais para prioridade e estimativa de tamanho:

```text
// @priority 1
// @burst 37
100A
110B
2201
320C
F000

.data
0A 0005
0B 0007
0C 0000
```

### Ambiente Testado e Requisitos

O código, os testes e o artigo em LaTeX foram testados em:

- **Sistema Operacional**: Debian GNU/Linux (`Linux 7.3.4+deb14-amd64`, arquitetura `x86_64`)
- **Compilador**: `g++ 16.2.0` (funciona com qualquer `g++ >= 9` com suporte a C++17)
- **Build**: `GNU Make 4.4.1`
- **Scripts de benchmark (opcional)**: `Python 3.14` (funciona com `Python >= 3.8`, usa apenas biblioteca padrão)
- **Compilação do artigo (opcional)**: `TeX Live` (`pdflatex`, `IEEEtran`, `tikz`, `pgfplots`, `algpseudocode`)

### Como Clonar, Compilar e Testar

#### 1. Clonar o repositório

Via HTTPS:
```bash
git clone https://github.com/1g0rX/OperationalSystem-Multicore.git
cd OperationalSystem-Multicore
```

Via SSH:
```bash
git clone git@github.com:1g0rX/OperationalSystem-Multicore.git
cd OperationalSystem-Multicore
```

#### 2. Compilar

```bash
make
```

Gera o binário `./simulador` com `-std=c++17 -Wall -Wextra -Wpedantic -O2`.

#### 3. Rodar os testes

```bash
make test
```

Para rodar cada módulo de teste individualmente:
```bash
make test_cpu        # RegisterBank, ULA, ControlUnit e CPUCore
make test_memory     # Fatiamento 12+4 bits, protecao SO, FIFO vs LRU e write-back
make test_scheduler  # FCFS, SJN, RR, Prioridade, preempcao e trava de lote
make test_multicore  # Integracao multicore, speedup e integridade de contexto
```

#### 4. Rodar simulações

Execução padrão (4 núcleos, Round Robin preemptivo, `quantum = 6`, LRU, 32 quadros):
```bash
make run
```

Execução com parâmetros próprios:
```bash
./simulador \
  --cores 4 \
  --policy sjn \
  --mode non-preemptive \
  --mem-policy lru \
  --frames 16 \
  --log logs/meu_teste.log
```

#### 5. Rodar a bateria experimental

```bash
make bench
```

Executa 36 cenários (1/2/4/8 núcleos, 4 políticas nos 2 modos, variação de *quantum* e FIFO vs. LRU de 6 a 48 quadros) e grava os resultados em `logs/benchmark_results.csv` e nos logs individuais em `logs/`.

#### 6. Limpar arquivos compilados

```bash
make clean
```

### Parâmetros da Linha de Comando (CLI)

| Opção | Valores | Padrão | Descrição |
| :--- | :--- | :---: | :--- |
| `--cores <n>` | Inteiro `>= 1` | `4` | Número de núcleos |
| `--policy <alg>` | `fcfs`, `sjn`, `rr`, `priority` | `fcfs` | Algoritmo de escalonamento |
| `--mode <modo>` | `non-preemptive`, `preemptive` | `non-preemptive` | Modo de execução |
| `--quantum <q>` | Inteiro `>= 1` | `6` | Instruções por fatia de tempo (modo preemptivo) |
| `--mem-policy <alg>` | `fifo`, `lru` | `lru` | Política de substituição de blocos na RAM |
| `--frames <k>` | Inteiro `>= 1` | `32` | Total de quadros físicos na RAM unificada |
| `--log <caminho>` | Caminho de arquivo | `logs/simulacao.log` | Caminho do arquivo de log detalhado |
| `--csv <caminho>` | Caminho de arquivo | *(desativado)* | Anexa resumo da execução em CSV |
| `--tag <nome>` | Texto | `default` | Rótulo do cenário no CSV |
| `--verbose` | Flag | *(desativado)* | Mostra eventos de despacho e preempção no terminal |
| `--help` | Flag | - | Exibe ajuda |

### Estrutura do Repositório

```text
.
├── main.cpp                                    # Interface CLI
├── Makefile                                    # Build, testes e benchmarks
├── README.md                                   # Documentação (PT/EN)
├── src/
│   ├── defines.hpp                             # ISA RISC 16-bits, constantes de memória e latências
│   ├── cpu/
│   │   ├── registers/                          # RegisterBank e CPUContext
│   │   ├── ula/                                # ULA 16-bits com detecção de overflow
│   │   ├── control/                            # ControlUnit integrada à MMU
│   │   └── core.hpp / .cpp                     # Núcleo de processamento (CPUCore)
│   ├── memory/                                 # MemoryManager (Modelo Tanenbaum, FIFO e LRU)
│   ├── scheduler/                              # PCB e Scheduler (FCFS, SJN, RR, Priority)
│   ├── kernel/                                 # MulticoreSimulator (motor ciclo a ciclo)
│   └── loader/                                 # JobParser e MetricsLogger (.log e .csv)
├── jobs/                                       # Lote de 12 programas RISC 16-bits (.txt)
├── tests/                                      # Testes unitários e de integração
├── scripts/
│   └── run_benchmarks.py                       # Script dos 4 experimentos
├── logs/                                       # Logs e CSVs gerados
└── docs/artigo/
    ├── artigo_simulador_multicore_ieee.tex     # Fonte LaTeX (IEEE Conference)
    └── artigo_simulador_multicore_ieee.pdf     # Artigo compilado em PDF
```

### Artigo Científico

O artigo no formato **IEEE Conference** (com fluxogramas dos módulos, pseudocódigos dos escalonadores e gráficos comparando a versão *multicore* com o *baseline single-core*) está em [`docs/artigo/artigo_simulador_multicore_ieee.pdf`](docs/artigo/artigo_simulador_multicore_ieee.pdf) (código-fonte em [`docs/artigo/artigo_simulador_multicore_ieee.tex`](docs/artigo/artigo_simulador_multicore_ieee.tex)).

### Equipe

- **Igor Moreira Lopes** (`igor.moreira.lopes22@gmail.com`)
- **Maria Eduarda Alves Barbosa** (`mariaeduardaalvesbarbosa13@gmail.com`)
- **Lorena Ávila de Souza Silva** (`lorenaavila15@outlook.com`)

Departamento de Computação (DECOM-DV), CEFET-MG, Campus Divinópolis.

---

## English

Deterministic simulator of a **16-bit RISC Multicore architecture**, written in **C++17** for the **Modern Operating Systems** course (DECOM-DV / CEFET-MG).

This project extends the previous single-core simulator ([OperationalSystem](https://github.com/msjujubr/OperationalSystem)) to multiple cores sharing a single physical memory, with Tanenbaum-style bit-sliced memory management (FIFO and LRU replacement) and four scheduling policies (FCFS, SJN, Round Robin, and Priority).

### Table of Contents

- [Concepts and How It Works](#concepts-and-how-it-works)
  - [16-bit RISC Multicore Architecture](#16-bit-risc-multicore-architecture)
  - [Closed Batch Execution](#closed-batch-execution)
  - [Memory Management (Tanenbaum Model)](#memory-management-tanenbaum-model)
  - [Scheduling Policies and Preemption](#scheduling-policies-and-preemption)
  - [Collected Metrics](#collected-metrics)
- [Tested Environment and Requirements](#tested-environment-and-requirements)
- [Clone, Build, and Test](#clone-build-and-test)
- [CLI Options](#cli-options)
- [Scientific Paper](#scientific-paper)
- [Authors](#authors)

### Concepts and How It Works

#### 16-bit RISC Multicore Architecture

RISC (*Reduced Instruction Set Computer*) is a processor design based on simple, fixed-width instructions. In this simulator, every instruction and memory word is 16 bits wide (`uint16_t`).

The original baseline had one CPU running one job at a time. This version creates $n$ cores (`CPUCore`, default `4`). Each core has its own 8 general-purpose registers (`R0`–`R7`), program counter (`PC`, pointing to the next instruction), instruction register (`IR`, holding the current instruction), ALU (`ULA`), and control unit. All cores share a single unified physical RAM (`MemoryManager`).

#### Closed Batch Execution

All job files are read from disk before cycle `0` and placed in the ready queue together. Once loading finishes, `scheduler.lockBatch()` permanently locks admission so no new process can enter during execution (any attempt throws `std::logic_error`). The simulator advances tick by tick in a fixed core order, so identical inputs always produce identical outputs.

#### Memory Management (Tanenbaum Model)

Programs do not index physical RAM directly. Every read or write goes through the MMU (`MemoryManager`), which translates logical addresses to physical ones:

- **Bit slicing**: each 16-bit logical address is split into two fields. The top 12 bits identify the block (similar to a page), and the bottom 4 bits give the offset inside that block:
  - `block = (addr >> 4) & 0x0FFF` (up to 4,096 blocks per process)
  - `offset = addr & 0x000F` (16 words per block)
  - Example: address `0x021A` maps to block `0x021`, word offset `0xA` (10).
- **Protected OS space**: addresses `0x0000` through `0x01FF` belong to the operating system. Any user-mode access in this range raises a `SEGFAULT` and aborts only the offending process.
- **Per-process block table and block faults**: each process has its own `PageTable`, keeping process memory isolated inside the shared RAM of $K$ physical frames. A hit costs 1 cycle; a miss (*block fault*) fetches the block from the simulated disk at a cost of 50 cycles.
- **Block replacement (FIFO and LRU)**: when physical RAM is full and a fault occurs, the MMU evicts a frame:
  - **FIFO** (*First-In, First-Out*): evicts the oldest loaded block regardless of recent usage.
  - **LRU** (*Least Recently Used*): evicts the block that has gone the longest without being accessed, keeping frequently used blocks in RAM.
- **Dirty bit and write-back**: writing to a block (`STORE`) sets its dirty bit. If a dirty block is evicted, it is written back to the simulated disk (+25 cycles) so updates are not lost.

#### Scheduling Policies and Preemption

The `Scheduler` assigns ready processes to idle cores. Each process stores its state in a **PCB** (*Process Control Block*), including saved registers, priority, waiting time, and execution counters.

- **FCFS** (*First Come, First Served*): dispatches processes in batch arrival order.
- **SJN** (*Shortest Job Next*): picks the process with the smallest estimated instruction count (`burst`), lowering average waiting time for short jobs. In preemptive mode, it compares remaining estimated burst.
- **Round Robin (RR)**: cycles through ready processes using a fixed time slice (*quantum*). When the quantum expires, the process returns to the back of the queue.
- **Priority**: picks the process with the lowest numeric priority value (`1` is highest), breaking ties in arrival order.

Execution modes:
- **Non-preemptive**: a process keeps its core until it executes `HALT` or hits a hardware fault.
- **Preemptive**: when a process reaches the quantum limit (or a higher-priority/shorter process is ready under Priority/SJN), a **context switch** saves `R0`–`R7`, `PC`, and `IR` into the PCB, requeues the process, and adds a 2-cycle switch penalty.

#### Collected Metrics

Each run writes a `.log` file and optionally appends a `.csv` row containing:
- **Makespan**: total clock cycles until the last process finishes.
- **Average waiting time**: average cycles spent waiting in the ready queue.
- **Average turnaround time**: average total time from batch start (`t = 0`) to completion.
- **Average response time**: average cycles until each process first runs on a core.
- **Per-core efficiency**: percentage of makespan cycles a core spent executing instructions.
- **Average CPU utilization**: mean efficiency across all $n$ cores.
- **Global throughput and IPC**: jobs completed per 1,000 cycles and instructions executed per cycle.

### Tested Environment and Requirements

Built and verified on:

- **Operating System**: Debian GNU/Linux (`Linux 7.3.4+deb14-amd64`, `x86_64`)
- **Compiler**: `g++ 16.2.0` (works with any `g++ >= 9` supporting C++17)
- **Build Tool**: `GNU Make 4.4.1`
- **Benchmark Runner (optional)**: `Python 3.14` (works with `Python >= 3.8`, standard library only)
- **Paper Compilation (optional)**: `TeX Live` (`pdflatex`, `IEEEtran`, `tikz`, `pgfplots`, `algpseudocode`)

### Clone, Build, and Test

#### 1. Clone

HTTPS:
```bash
git clone https://github.com/1g0rX/OperationalSystem-Multicore.git
cd OperationalSystem-Multicore
```

SSH:
```bash
git clone git@github.com:1g0rX/OperationalSystem-Multicore.git
cd OperationalSystem-Multicore
```

#### 2. Build

```bash
make
```

Builds `./simulador` with `-std=c++17 -Wall -Wextra -Wpedantic -O2`.

#### 3. Run tests

```bash
make test
```

Individual test suites:
```bash
make test_cpu        # RegisterBank, ALU, ControlUnit, and CPUCore
make test_memory     # 12+4 bit slicing, OS protection, FIFO vs LRU, write-back
make test_scheduler  # FCFS, SJN, RR, Priority, preemption, and batch lock
make test_multicore  # Multicore integration, speedup, and context integrity
```

#### 4. Run simulations

Default run (4 cores, preemptive Round Robin, `quantum = 6`, LRU, 32 physical frames):
```bash
make run
```

Custom run:
```bash
./simulador \
  --cores 4 \
  --policy sjn \
  --mode non-preemptive \
  --mem-policy lru \
  --frames 16 \
  --log logs/custom_run.log
```

#### 5. Run the benchmark suite

```bash
make bench
```

Runs 36 configurations (1/2/4/8 cores, all 4 scheduling policies in both modes, quantum sweep, and FIFO vs. LRU across 6–48 frames) and writes `logs/benchmark_results.csv` plus per-run logs in `logs/`.

#### 6. Clean build files

```bash
make clean
```

### CLI Options

| Option | Values | Default | Description |
| :--- | :--- | :---: | :--- |
| `--cores <n>` | Integer `>= 1` | `4` | Number of processing cores |
| `--policy <alg>` | `fcfs`, `sjn`, `rr`, `priority` | `fcfs` | Scheduling policy |
| `--mode <mode>` | `non-preemptive`, `preemptive` | `non-preemptive` | Execution mode |
| `--quantum <q>` | Integer `>= 1` | `6` | Instructions per time slice (preemptive mode) |
| `--mem-policy <alg>` | `fifo`, `lru` | `lru` | MMU block replacement policy |
| `--frames <k>` | Integer `>= 1` | `32` | Physical frames in unified RAM |
| `--log <path>` | File path | `logs/simulacao.log` | Detailed log output path |
| `--csv <path>` | File path | *(disabled)* | Appends summary metrics to CSV |
| `--tag <name>` | String | `default` | Scenario label written to CSV |
| `--verbose` | Flag | *(disabled)* | Prints dispatch and preemption events to stdout |
| `--help` | Flag | - | Prints usage help |

### Scientific Paper

The **IEEE Conference** paper (with module flowcharts, scheduler pseudocodes, and charts comparing multicore runs against the single-core baseline) is at [`docs/artigo/artigo_simulador_multicore_ieee.pdf`](docs/artigo/artigo_simulador_multicore_ieee.pdf) (LaTeX source at [`docs/artigo/artigo_simulador_multicore_ieee.tex`](docs/artigo/artigo_simulador_multicore_ieee.tex)).

### Authors

- **Igor Moreira Lopes** (`igor.moreira.lopes22@gmail.com`)
- **Maria Eduarda Alves Barbosa** (`mariaeduardaalvesbarbosa13@gmail.com`)
- **Lorena Ávila de Souza Silva** (`lorenaavila15@outlook.com`)

Department of Computing (DECOM-DV), CEFET-MG, Divinópolis Campus, Brazil.

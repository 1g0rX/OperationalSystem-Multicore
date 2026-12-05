# OperationalSystem-Multicore

![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)
![Build](https://img.shields.io/badge/Build-GNU%20Make-orange.svg)
![Platform](https://img.shields.io/badge/Platform-Linux%20x86__64-lightgrey.svg)
![Paper](https://img.shields.io/badge/Artigo-IEEE%20Conference-green.svg)

[Português](#português) | [English](#english)

---

## Português

Simulador determinístico de uma arquitetura **RISC 16-bits Multicore**, desenvolvido em **C++17** como Trabalho Final da disciplina de **Sistemas Operacionais Modernos** (DECOM-DV / CEFET-MG).

O projeto expande o simulador *single-core* anterior ([OperationalSystem](https://github.com/msjujubr/OperationalSystem)) para múltiplos núcleos de processamento compartilhando uma única memória principal unificada, com gerenciamento de memória no Modelo Tanenbaum (endereçamento fatiado em bits e substituição FIFO/LRU) e escalonamento dinâmico (FCFS, SJN, Round Robin e Prioridade) nos modos não preemptivo e preemptivo.

### Arquitetura e Funcionalidades

- **Arquitetura Multicore ($n$ núcleos)**: cada núcleo (`CPUCore`) possui banco de 8 registradores gerais de 16 bits (`R0` a `R7`), `PC`, `IR`, `ULA` e `ControlUnit` próprios, compartilhando a mesma instância de memória principal (`MemoryManager`). O número de núcleos é configurável via linha de comando (padrão: `4`).
- **Lote Fechado Determinístico**: todos os programas são carregados do disco antes do ciclo $t = 0$. Após a carga inicial, `scheduler.lockBatch()` bloqueia permanentemente a admissão de novos processos durante a execução, lançando `std::logic_error` em qualquer tentativa posterior.
- **Gerenciamento de Memória (Modelo Tanenbaum)**:
  - Palavras de 16 bits (`uint16_t`).
  - Endereçamento lógico de 16 bits fatiado em **12 bits de número de bloco** (`(addr >> 4) & 0x0FFF`) e **4 bits de deslocamento interno** (`addr & 0x000F`), formando blocos de 16 palavras.
  - Área protegida do sistema operacional (`0x0000` a `0x01FF`): acessos de usuário nessa faixa geram `SEGFAULT` e encerram o processo infrator.
  - Tabela de blocos por processo (`PageTable`), disco/swap simulado (*backing store*) com *dirty bit* (*write-back*) e políticas de substituição **FIFO** e **LRU**.
- **Políticas de Escalonamento**:
  - `FCFS` (*First Come, First Served*)
  - `SJN` (*Shortest Job Next*, com critério de tempo restante no modo preemptivo)
  - `RR` (*Round Robin* com *quantum* configurável)
  - `PRIORITY` (Escalonamento por Prioridade; menor valor numérico indica maior prioridade)
- **Modos de Execução**:
  - **Não preemptivo**: cada processo ocupa o núcleo até executar `HALT` ou sofrer interrupção de hardware.
  - **Preemptivo**: os processos respeitam um *quantum* de tempo (além de preempção por prioridade/SJN), com salvamento e restauração de contexto (`CPUContext`) no `PCB`.
- **Coleta de Métricas e Logs**: grava arquivos `.log` detalhados e linhas em `.csv` contendo tempo médio de espera, tempo médio de retorno, tempo médio de resposta, utilização média da CPU, eficiência por núcleo, *throughput* global (jobs/1.000 ciclos e IPC), trocas de contexto e telemetria da MMU (*hits*, *faults*, *evictions* e *write-backs*).

### Conjunto de Instruções (ISA RISC 16-bits)

| Instrução | Opcode | Formato / Descrição |
| :--- | :---: | :--- |
| `LOAD` | `0x1` | Carrega palavra da memória (`0x0200 + addr`) para registrador |
| `ADD` | `0x2` | Soma aritmética (`Rd = Rf1 + Rf2`) |
| `STORE` | `0x3` | Armazena registrador na memória (`0x0200 + addr`) |
| `SUB` | `0x4` | Subtração aritmética (`Rd = Rf1 - Rf2`) |
| `AND` | `0x5` | Operação lógica AND bit a bit |
| `OR` | `0x6` | Operação lógica OR bit a bit |
| `BEQ` | `0x7` | Desvio condicional se `Rd == Rf1` |
| `JUMP` | `0x8` | Salto incondicional relativo a `0x0200` |
| `HALT` | `0xF` | Encerra a execução do processo |

Os arquivos de programa (`.txt`) são compatíveis com o formato do *baseline* e aceitam diretivas opcionais em comentários no cabeçalho:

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

O simulador, a suíte de testes e o artigo LaTeX foram validados no seguinte ambiente:

- **Sistema Operacional**: Debian GNU/Linux (`Linux 7.3.4+deb14-amd64`, arquitetura `x86_64`)
- **Compilador**: `g++ 16.2.0` (compatível com qualquer `g++ >= 9` com suporte a C++17)
- **Automação de Build**: `GNU Make 4.4.1`
- **Benchmarks (opcional)**: `Python 3.14` (compatível com `Python >= 3.8`, apenas biblioteca padrão)
- **Artigo PDF (opcional)**: `TeX Live` (`pdflatex`, `IEEEtran`, `tikz`, `pgfplots`, `algpseudocode`)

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

#### 2. Compilar o simulador

```bash
make
```

O executável `./simulador` é compilado com `-std=c++17 -Wall -Wextra -Wpedantic -O2`.

#### 3. Executar a suíte de testes automatizados

```bash
make test
```

Também é possível executar cada módulo de teste separadamente:
```bash
make test_cpu        # RegisterBank, ULA, ControlUnit e CPUCore
make test_memory     # Fatiamento 12+4 bits, protecao SO, FIFO vs LRU e write-back
make test_scheduler  # FCFS, SJN, RR, Prioridade, preempcao e trava de lote
make test_multicore  # Integracao multicore, speedup e integridade de contexto
```

#### 4. Executar simulações

Execução padrão (4 núcleos, Round Robin preemptivo, `quantum = 6`, LRU, 32 quadros):
```bash
make run
```

Execução personalizada via CLI:
```bash
./simulador \
  --cores 4 \
  --policy sjn \
  --mode non-preemptive \
  --mem-policy lru \
  --frames 16 \
  --log logs/meu_teste.log
```

#### 5. Executar a bateria experimental completa

```bash
make bench
```

Executa 36 cenários (escalabilidade `1/2/4/8` núcleos, 4 políticas nos 2 modos, variação de *quantum* e FIFO vs. LRU de 6 a 48 quadros) e exporta os resultados consolidados em `logs/benchmark_results.csv` e logs individuais em `logs/`.

#### 6. Limpar artefatos de compilação

```bash
make clean
```

### Parâmetros da Linha de Comando (CLI)

| Opção | Valores Aceitos | Padrão | Descrição |
| :--- | :--- | :---: | :--- |
| `--cores <n>` | Inteiro `>= 1` | `4` | Quantidade de núcleos de processamento |
| `--policy <alg>` | `fcfs`, `sjn`, `rr`, `priority` | `fcfs` | Política de escalonamento |
| `--mode <modo>` | `non-preemptive`, `preemptive` | `non-preemptive` | Modo de execução |
| `--quantum <q>` | Inteiro `>= 1` | `6` | Fatia de tempo em instruções (modo preemptivo) |
| `--mem-policy <alg>` | `fifo`, `lru` | `lru` | Política de substituição de blocos na MMU |
| `--frames <k>` | Inteiro `>= 1` | `32` | Número de quadros físicos na RAM unificada |
| `--log <caminho>` | Caminho de arquivo | `logs/simulacao.log` | Arquivo de saída do relatório completo |
| `--csv <caminho>` | Caminho de arquivo | *(desativado)* | Anexa métricas resumidas em formato CSV |
| `--tag <nome>` | Texto | `default` | Identificador do cenário no CSV |
| `--verbose` | Flag | *(desativado)* | Exibe eventos de despacho e preempção no terminal |
| `--help` | Flag | - | Exibe ajuda de uso |

### Estrutura do Repositório

```text
.
├── main.cpp                    # Interface CLI
├── Makefile                    # Regras de build, testes e benchmarks
├── README.md                   # Documentação (PT/EN)
├── src/
│   ├── defines.hpp             # ISA RISC 16-bits, constantes de memória e latências
│   ├── cpu/
│   │   ├── registers/          # RegisterBank e CPUContext
│   │   ├── ula/                # ULA 16-bits com detecção de overflow
│   │   ├── control/            # ControlUnit integrada à MMU
│   │   └── core.hpp / .cpp     # Núcleo de processamento (CPUCore)
│   ├── memory/                 # MemoryManager (Modelo Tanenbaum, FIFO e LRU)
│   ├── scheduler/              # PCB e Scheduler (FCFS, SJN, RR, Priority)
│   ├── kernel/                 # MulticoreSimulator (motor tick-by-tick)
│   └── loader/                 # JobParser e MetricsLogger (.log e .csv)
├── jobs/                       # Lote de 12 programas RISC 16-bits (.txt)
├── tests/                      # Suítes de testes unitários e de integração
├── scripts/
│   └── run_benchmarks.py       # Automação dos 4 experimentos
├── logs/                       # Logs e CSVs gerados pelas simulações
└── docs/artigo/
    ├── artigo_simulador_multicore_ieee.tex   # Fonte LaTeX do artigo científico (IEEE Conference)
    └── artigo_simulador_multicore_ieee.pdf   # Artigo científico compilado em PDF
```

### Documentação Científica

O artigo completo no formato **IEEE Conference** (com fluxogramas em TikZ, pseudocódigos dos escalonadores e gráficos comparando *multicore* vs. *baseline single-core*) está disponível em [`docs/artigo/artigo_simulador_multicore_ieee.pdf`](docs/artigo/artigo_simulador_multicore_ieee.pdf) (fonte em [`docs/artigo/artigo_simulador_multicore_ieee.tex`](docs/artigo/artigo_simulador_multicore_ieee.tex)).

### Equipe

- **Igor Moreira Lopes** — `igor.moreira.lopes22@gmail.com`
- **Maria Eduarda Alves Barbosa** — `mariaeduardaalvesbarbosa13@gmail.com`
- **Lorena Ávila de Souza Silva** — `lorenaavila15@outlook.com`

**Instituição**: Departamento de Computação (DECOM-DV) — CEFET-MG, Campus Divinópolis.

---

## English

Deterministic simulator of a **16-bit RISC Multicore architecture**, written in **C++17** as the final project for the **Modern Operating Systems** course (DECOM-DV / CEFET-MG).

This repository extends the previous single-core baseline simulator ([OperationalSystem](https://github.com/msjujubr/OperationalSystem)) to support multiple processing cores sharing a unified physical memory, Tanenbaum-style bit-sliced memory management with FIFO and LRU replacement policies, and dynamic scheduling (FCFS, SJN, Round Robin, and Priority) under both non-preemptive and preemptive modes.

### Architecture and Features

- **Multicore Architecture ($n$ cores)**: each `CPUCore` owns an independent 16-bit register bank (`R0`–`R7`, `PC`, `IR`), `ULA` (ALU), and `ControlUnit`, while all cores share a single unified physical RAM managed by `MemoryManager`. Core count is configurable via CLI (default: `4`).
- **Closed-Batch Deterministic Execution**: all job files are loaded from disk prior to cycle $t = 0$. Once loaded, `scheduler.lockBatch()` strictly forbids admitting new processes during execution, throwing `std::logic_error` on any subsequent admission attempt.
- **Memory Management (Tanenbaum Model)**:
  - 16-bit words (`uint16_t`).
  - 16-bit logical addresses sliced into **12-bit block number** (`(addr >> 4) & 0x0FFF`) and **4-bit internal offset** (`addr & 0x000F`), yielding 16-word blocks.
  - Protected OS address space (`0x0000`–`0x01FF`): user accesses below `0x0200` raise a `SEGFAULT` interrupt and terminate only the offending process.
  - Per-process block tables (`PageTable`), simulated disk backing store with dirty-bit write-back, and **FIFO** / **LRU** replacement policies.
- **Scheduling Policies**:
  - `FCFS` (First Come, First Served)
  - `SJN` (Shortest Job Next; uses remaining burst in preemptive mode)
  - `RR` (Round Robin with configurable quantum)
  - `PRIORITY` (Priority Scheduling; lower numeric value means higher priority)
- **Execution Modes**:
  - **Non-preemptive**: tasks run to completion (`HALT` or hardware fault) without interruption.
  - **Preemptive**: tasks obey a configurable time quantum (plus priority/SJN preemption), performing full `CPUContext` save/restore on each `PCB`.
- **Metrics and Logging**: exports detailed `.log` reports and `.csv` rows containing average waiting time, average turnaround time, average response time, average CPU utilization, per-core efficiency, global throughput (jobs per 1,000 cycles and IPC), context switch counts, and MMU telemetry (hits, block faults, evictions, and write-backs).

### Tested Environment and Requirements

The simulator, test suites, and IEEE paper were built and verified on:

- **Operating System**: Debian GNU/Linux (`Linux 7.3.4+deb14-amd64`, `x86_64`)
- **Compiler**: `g++ 16.2.0` (compatible with any `g++ >= 9` supporting C++17)
- **Build Tool**: `GNU Make 4.4.1`
- **Benchmark Runner (optional)**: `Python 3.14` (compatible with `Python >= 3.8`, standard library only)
- **Paper Compilation (optional)**: `TeX Live` (`pdflatex`, `IEEEtran`, `tikz`, `pgfplots`, `algpseudocode`)

### Clone, Build, and Test

#### 1. Clone the repository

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

Compiles `./simulador` with `-std=c++17 -Wall -Wextra -Wpedantic -O2`.

#### 3. Run automated tests

```bash
make test
```

Run individual test suites if needed:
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

Custom CLI run:
```bash
./simulador \
  --cores 4 \
  --policy sjn \
  --mode non-preemptive \
  --mem-policy lru \
  --frames 16 \
  --log logs/custom_run.log
```

#### 5. Run the full benchmark suite

```bash
make bench
```

Runs 36 configurations (1/2/4/8-core scaling, all 4 scheduling policies in both modes, quantum sweep, and FIFO vs. LRU from 6 to 48 frames), writing `logs/benchmark_results.csv` and per-run `.log` files in `logs/`.

#### 6. Clean build artifacts

```bash
make clean
```

### CLI Options

| Option | Accepted Values | Default | Description |
| :--- | :--- | :---: | :--- |
| `--cores <n>` | Integer `>= 1` | `4` | Number of processing cores |
| `--policy <alg>` | `fcfs`, `sjn`, `rr`, `priority` | `fcfs` | Scheduling policy |
| `--mode <mode>` | `non-preemptive`, `preemptive` | `non-preemptive` | Execution mode |
| `--quantum <q>` | Integer `>= 1` | `6` | Time slice in instructions (preemptive mode) |
| `--mem-policy <alg>` | `fifo`, `lru` | `lru` | MMU block replacement policy |
| `--frames <k>` | Integer `>= 1` | `32` | Number of physical frames in unified RAM |
| `--log <path>` | File path | `logs/simulacao.log` | Detailed simulation log output path |
| `--csv <path>` | File path | *(disabled)* | Appends summary metrics to a CSV file |
| `--tag <name>` | String | `default` | Scenario label written to CSV |
| `--verbose` | Flag | *(disabled)* | Prints dispatch and preemption events to stdout |
| `--help` | Flag | - | Displays usage instructions |

### Scientific Paper

The full **IEEE Conference** paper (with TikZ module flowcharts, scheduler pseudocodes, and pgfplots comparisons between the multicore simulator and the single-core baseline) is available at [`docs/artigo/artigo_simulador_multicore_ieee.pdf`](docs/artigo/artigo_simulador_multicore_ieee.pdf) (LaTeX source at [`docs/artigo/artigo_simulador_multicore_ieee.tex`](docs/artigo/artigo_simulador_multicore_ieee.tex)).

### Authors

- **Igor Moreira Lopes** — `igor.moreira.lopes22@gmail.com`
- **Maria Eduarda Alves Barbosa** — `mariaeduardaalvesbarbosa13@gmail.com`
- **Lorena Ávila de Souza Silva** — `lorenaavila15@outlook.com`

**Affiliation**: Department of Computing (DECOM-DV) — CEFET-MG, Divinópolis Campus, Brazil.

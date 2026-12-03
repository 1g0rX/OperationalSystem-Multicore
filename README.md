# Simulador de Arquitetura Multicore RISC 16-bits

![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)
![Make](https://img.shields.io/badge/Build-Make-orange.svg)
![IEEE](https://img.shields.io/badge/Artigo-IEEE%20Conference-green.svg)

Simulador determinístico de uma arquitetura **RISC 16-bits Multicore**, desenvolvido em **C++17** como Trabalho Final da disciplina de **Sistemas Operacionais Modernos** (Prof. Michel Pires da Silva — DECOM-DV / CEFET-MG).

O projeto expande diretamente o simulador *single-core* baseline ([OperationalSystem](https://github.com/msjujubr/OperationalSystem)) para suportar múltiplos núcleos de processamento compartilhando memória principal unificada, gerenciamento de memória no **Modelo Tanenbaum** com fatiamento de bits e políticas clássicas de substituição (**FIFO** e **LRU**), além de escalonamento dinâmico (**FCFS**, **SJN**, **Round Robin** e **Prioridade**) nos cenários **não preemptivo** e **preemptivo**.

---

## Características Principais

- **Arquitetura Multicore ($n$ núcleos)**: Cada núcleo (`CPUCore`) possui `RegisterBank` (`R0..R7`, `PC`, `IR`), `ULA` de 16 bits e `ControlUnit` próprios, compartilhando uma única RAM física unificada.
- **Lote Fechado Determinístico**: Todos os programas são lidos do disco antes do ciclo $t = 0$; após a carga, a admissão é travada (`lockBatch()`), proibindo estritamente a entrada de novos processos durante a execução.
- **Memória (Modelo Tanenbaum)**:
  - Palavras de 16 bits (`uint16_t`).
  - Endereçamento lógico de 16 bits fatiado em **12 bits de bloco** (`(addr >> 4) & 0x0FFF`) e **4 bits de deslocamento interno** (`addr & 0x000F`, blocos de 16 palavras).
  - Proteção da área reservada do SO (`0x0000`–`0x01FF`, lançando `SEGFAULT`).
  - Tabelas de blocos por processo, área de disco/swap com *dirty bit* (*write-back*) e substituição **FIFO** e **LRU**.
- **Políticas de Escalonamento**: `FCFS`, `SJN`, `RR` (Round Robin) e `PRIORITY` (menor valor = maior prioridade), nos modos **não preemptivo** e **preemptivo** (com *quantum* configurável, salvamento e restauração de `CPUContext` no `PCB`).
- **Logs e Métricas Completas**: Geração automática de relatórios `.log` e `.csv` registrando tempo médio de espera, tempo médio de execução (retorno), tempo médio de resposta, utilização média da CPU, eficiência por núcleo, *throughput* global, trocas de contexto e telemetria de memória.

---

## Estrutura do Repositório

```text
.
├── main.cpp                    # Interface CLI configurável
├── Makefile                    # Compilação, testes e benchmarks
├── src/
│   ├── defines.hpp             # ISA RISC 16-bits, constantes de fatiamento e latências
│   ├── cpu/                    # RegisterBank, ULA, ControlUnit e CPUCore
│   ├── memory/                 # MemoryManager (MMU Tanenbaum, FIFO e LRU)
│   ├── scheduler/              # PCB e Scheduler (FCFS, SJN, RR, Priority)
│   ├── kernel/                 # MulticoreSimulator (motor tick-by-tick)
│   └── loader/                 # JobParser e MetricsLogger (.log / .csv)
├── jobs/                       # Lote de 12 programas RISC 16-bits (.txt)
├── tests/                      # Suíte de testes unitários e de integração
├── scripts/                    # Automação da bateria experimental (Python)
├── logs/                       # Logs e CSVs gerados pelas simulações
└── docs/artigo/                # Artigo científico no formato IEEE (LaTeX + PDF)
```

---

## Compilação e Execução

### Pré-requisitos
- `g++` com suporte a C++17
- `make`
- `python3` (opcional, para rodar a bateria experimental automatizada)

### Compilar
```bash
make
```

### Executar Testes Unitários e de Integração
```bash
make test
```

### Executar Simulação Padrão (4 núcleos, RR preemptivo, quantum=6, LRU, 32 quadros)
```bash
make run
```

### Executar com Parâmetros Personalizados (CLI)
```bash
./simulador \
  --cores 4 \
  --policy sjn \
  --mode non-preemptive \
  --mem-policy lru \
  --frames 16 \
  --log logs/meu_experimento.log
```

### Executar Bateria Experimental Completa (Baseline Single-Core vs Multicore)
```bash
make bench
```

---

## Equipe
- **Igor Moreira Lopes** — `igor.moreira.lopes22@gmail.com`
- **Maria Eduarda Alves Barbosa** — `mariaeduardaalvesbarbosa13@gmail.com`
- **Lorena Ávila de Souza Silva** — `lorenaavila15@outlook.com`

**Instituição**: DECOM-DV / CEFET-MG — Campus Divinópolis

# ==============================================================================
# Makefile - Simulador de Arquitetura Multicore RISC 16-bits
# Sistemas Operacionais Modernos — DECOM-DV / CEFET-MG
# ==============================================================================

CXX       := g++
CXXFLAGS  := -std=c++17 -Wall -Wextra -Wpedantic -O2 -I. -Isrc
LDFLAGS   :=

BUILD_DIR := build
TARGET    := simulador

COMMON_SRCS := \
	src/memory/memory_manager.cpp \
	src/cpu/registers/register_bank.cpp \
	src/cpu/ula/ula.cpp \
	src/cpu/control/control_unit.cpp \
	src/cpu/core.cpp \
	src/scheduler/scheduler.cpp \
	src/loader/job_parser.cpp \
	src/loader/logger.cpp \
	src/kernel/simulator.cpp

COMMON_OBJS := $(patsubst %.cpp, $(BUILD_DIR)/%.o, $(COMMON_SRCS))
MAIN_OBJ    := $(BUILD_DIR)/main.o

TEST_CPU_BIN       := $(BUILD_DIR)/test_cpu
TEST_MEMORY_BIN    := $(BUILD_DIR)/test_memory
TEST_SCHEDULER_BIN := $(BUILD_DIR)/test_scheduler
TEST_MULTICORE_BIN := $(BUILD_DIR)/test_multicore

.PHONY: all run test test_cpu test_memory test_scheduler test_multicore bench clean help

all: $(TARGET)

$(TARGET): $(MAIN_OBJ) $(COMMON_OBJS)
	@mkdir -p logs
	@echo "==> Ligando executavel: $@"
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)
	@echo "==> Compilacao concluida: ./$(TARGET)"

$(BUILD_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

run: $(TARGET)
	@mkdir -p logs
	./$(TARGET) --cores 4 --policy rr --mode preemptive --quantum 6 --mem-policy lru --frames 32 --log logs/simulacao_padrao.log

$(TEST_CPU_BIN): $(BUILD_DIR)/tests/test_cpu.o $(COMMON_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_MEMORY_BIN): $(BUILD_DIR)/tests/test_memory.o $(COMMON_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_SCHEDULER_BIN): $(BUILD_DIR)/tests/test_scheduler.o $(COMMON_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_MULTICORE_BIN): $(BUILD_DIR)/tests/test_multicore.o $(COMMON_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@

test_cpu: $(TEST_CPU_BIN)
	@echo "--- Testes Unitarios: CPU Modular ---"
	@./$(TEST_CPU_BIN)

test_memory: $(TEST_MEMORY_BIN)
	@echo "--- Testes Unitarios: MMU (Tanenbaum / FIFO / LRU) ---"
	@./$(TEST_MEMORY_BIN)

test_scheduler: $(TEST_SCHEDULER_BIN)
	@echo "--- Testes Unitarios: Escalonador (FCFS / SJN / RR / Priority) ---"
	@./$(TEST_SCHEDULER_BIN)

test_multicore: $(TEST_MULTICORE_BIN)
	@echo "--- Testes de Integracao: Simulador Multicore ---"
	@./$(TEST_MULTICORE_BIN)

test: test_cpu test_memory test_scheduler test_multicore
	@echo "======================================================="
	@echo "  TODOS OS TESTES PASSARAM COM SUCESSO!"
	@echo "======================================================="

bench: $(TARGET)
	python3 scripts/run_benchmarks.py

clean:
	rm -rf $(BUILD_DIR) $(TARGET)

help:
	@echo "Comandos disponiveis:"
	@echo "  make       - Compila o simulador multicore"
	@echo "  make run   - Executa simulacao padrao (4 nucleos, RR preemptivo, LRU)"
	@echo "  make test  - Executa toda a suite de testes unitarios e de integracao"
	@echo "  make bench - Executa bateria experimental completa (single-core vs multicore)"
	@echo "  make clean - Remove artefatos de compilacao"

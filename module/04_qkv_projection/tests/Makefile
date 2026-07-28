# Module 4: Q/K/V Linear projection — build & verify

CXX ?= g++
CXXFLAGS ?= -O2 -std=c++17 -Wall

DEFAULT_PY := python
ifeq ($(OS),Windows_NT)
EXEEXT := .exe
RUN_PREFIX := .\\
RM_FILE := del /Q
RM_DIR := rmdir /S /Q
ifneq ($(wildcard ../.venv/Scripts/python.exe),)
DEFAULT_PY := ../.venv/Scripts/python.exe
endif
else
EXEEXT :=
RUN_PREFIX := ./
RM_FILE := rm -f
RM_DIR := rm -rf
ifneq ($(wildcard ../.venv/bin/python),)
DEFAULT_PY := ../.venv/bin/python
endif
endif

PY ?= $(DEFAULT_PY)
QKV_CPP := qkv_cpp$(EXEEXT)
HLS_TB := hls/qkv_tb$(EXEEXT)

.PHONY: all py cpp compare clean hls-csim

# Full flow with placeholder weights (flow-only; won't match golden).
all: py cpp compare

# Python reference: produces out/*.npy and out/*.bin
py:
	$(PY) qkv_reference.py --dump-bin

# With real weights (once exported from the model):
#   make py-real WEIGHTS=path/to/layer0_qkv_weights
py-real:
	$(PY) qkv_reference.py --dump-bin --weights-dir $(WEIGHTS)

# Build + run C++ reference
cpp: $(QKV_CPP)
	$(RUN_PREFIX)$(QKV_CPP) out

$(QKV_CPP): qkv_reference.cpp
	$(CXX) $(CXXFLAGS) $< -o $@

# Check C++ fp32 == Python fp32
compare:
	$(PY) compare_py_cpp.py

# Compare Python fp16 output against golden trace (only meaningful with real weights)
compare-golden:
	$(PY) compare_npy.py \
	  ../qwen25_0p5b_instruct_full_generation_trace/00_prefill_full_prompt/layer_00_transformer_block/attention_q_projection.npy \
	  out/attention_q_projection.npy

clean:
	-$(RM_FILE) qkv_cpp qkv_cpp.exe
	-$(RM_DIR) out
	-$(RM_FILE) hls\qkv_tb hls\qkv_tb.exe

# --- HLS ---
# C simulation of the HLS kernel with plain g++ (no Vitis needed).
# Requires `make py` first to produce out/*.bin.
hls-csim: $(HLS_TB)
	cd hls && $(RUN_PREFIX)qkv_tb$(EXEEXT) ../out

$(HLS_TB): hls/qkv_kernel.cpp hls/qkv_tb.cpp hls/qkv_kernel.hpp
	$(CXX) $(CXXFLAGS) -Wno-unknown-pragmas -Wno-unused-label -Ihls \
	  hls/qkv_kernel.cpp hls/qkv_tb.cpp -o $(HLS_TB)

# Real Vitis HLS synthesis (needs vitis_hls on PATH):
#   make hls-synth
hls-synth:
	cd hls && vitis_hls -f run_hls.tcl

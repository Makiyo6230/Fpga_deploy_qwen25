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
CPP := attention_output_cpp$(EXEEXT)
HLS_TB := hls/attention_output_tb$(EXEEXT)
MODEL ?= ../models/Qwen2.5-0.5B-Instruct

.PHONY: all weights py cpp hls-csim small clean
all: weights py cpp hls-csim
weights:
	$(PY) export_o_proj_weight.py $(MODEL) --layer 0 --out-dir layer0_o_proj
py:
	$(PY) attention_output_reference.py --dump-bin
cpp: $(CPP)
	$(RUN_PREFIX)$(CPP) out
$(CPP): attention_output_reference.cpp
	$(CXX) $(CXXFLAGS) $< -o $@
hls-csim: $(HLS_TB)
	cd hls && $(RUN_PREFIX)attention_output_tb$(EXEEXT) ../out
$(HLS_TB): hls/attention_output_kernel.cpp hls/attention_output_tb.cpp hls/attention_output_kernel.hpp
	$(CXX) $(CXXFLAGS) -Wno-unknown-pragmas -Wno-unused-label -Ihls \
	  hls/attention_output_kernel.cpp hls/attention_output_tb.cpp -o $(HLS_TB)
small:
	$(PY) generate_small_bins.py
clean:
	-$(RM_FILE) attention_output_cpp.exe attention_output_cpp
	-$(RM_FILE) hls\attention_output_tb.exe hls\attention_output_tb
	-$(RM_DIR) out
	-$(RM_DIR) out_small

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
CPP := residual_add_cpp$(EXEEXT)
HLS_TB := hls/residual_add_tb$(EXEEXT)

.PHONY: all py cpp hls-csim small clean
all: py cpp hls-csim
py:
	$(PY) residual_add_reference.py --dump-bin
cpp: $(CPP)
	$(RUN_PREFIX)$(CPP) out
$(CPP): residual_add_reference.cpp
	$(CXX) $(CXXFLAGS) $< -o $@
hls-csim: $(HLS_TB)
	cd hls && $(RUN_PREFIX)residual_add_tb$(EXEEXT) ../out
$(HLS_TB): hls/residual_add_kernel.cpp hls/residual_add_tb.cpp hls/residual_add_kernel.hpp
	$(CXX) $(CXXFLAGS) -Wno-unknown-pragmas -Wno-unused-label -Ihls \
	  hls/residual_add_kernel.cpp hls/residual_add_tb.cpp -o $(HLS_TB)
small:
	$(PY) generate_small_bins.py
clean:
	-$(RM_FILE) residual_add_cpp.exe residual_add_cpp
	-$(RM_FILE) hls\residual_add_tb.exe hls\residual_add_tb
	-$(RM_DIR) out
	-$(RM_DIR) out_small

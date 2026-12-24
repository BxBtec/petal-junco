# Junco: códec, lector y reproductor. Ver README.md.
SHELL := /bin/sh
CXX ?= c++
B := construido
UNAME := $(shell uname -s)
ifeq ($(UNAME),Darwin)
export CPLUS_INCLUDE_PATH ?= $(shell xcrun --sdk macosx --show-sdk-path)/usr/include/c++/v1
endif
# -ffp-contract=off y fijo.hpp hacen que el archivo sea el mismo en toda máquina. No cambiarlos.
OPC := -std=c++20 -O3 -DNDEBUG -DPETAL_FFT_PORTATIL -DUNIVERSAL_JUNCO -DUNIVERSAL_COMUN -DESCRITOR_IGUAL -ffp-contract=off -include codec/nucleo/onda/fijo.hpp -Icodec/zlib -w -MMD -MP $(EXTRA)
ZOBJ := $(patsubst codec/zlib/%.c,$(B)/z_%.o,$(wildcard codec/zlib/*.c))
NOBJ := $(addprefix $(B)/,nucleo.o filtros.o afines.o afin_corto.o Flujo.o lector.o)
.PHONY: todo codec app abrir instalar probar limpiar graficos
todo: codec
codec: $(B)/junco $(B)/libjunco.a
$(B):
	mkdir -p $@
$(B)/z_%.o: codec/zlib/%.c | $(B)
	$(CC) -O2 -w -DHAVE_UNISTD_H -Dfdopen=fdopen $(EXTRA) -c $< -o $@
$(B)/%.o: codec/%.cpp | $(B)
	$(CXX) $(OPC) -c $< -o $@
$(B)/%.o: codec/nucleo/onda/%.cpp | $(B)
	$(CXX) $(OPC) -c $< -o $@
$(B)/libjunco.a: $(NOBJ) $(ZOBJ)
	rm -f $@ && ar rcs $@ $^
$(B)/junco: $(B)/junco.o $(B)/libjunco.a
	$(CXX) $(EXTRA) $^ -pthread -o $@
limpiar:
	rm -rf $(B)
-include $(wildcard $(B)/*.d)

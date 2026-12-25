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
# Formato por unidades. En x86 el lector se compila tres veces y elige al ejecutarse.
CLANG := $(findstring clang,$(shell $(CXX) --version 2>/dev/null))
MAQUINA := $(shell $(CXX) $(filter-out -fsanitize%,$(EXTRA)) -dumpmachine 2>/dev/null)
TOPE := $(if $(CLANG),-fconstexpr-steps=100000000,-fconstexpr-ops-limit=1000000000 -fconstexpr-loop-limit=10000000)
RUTAS := $(if $(filter x86_64%,$(MAQUINA)),$(if $(findstring PETAL_SIN_SIMD,$(EXTRA)),propia,sse2 sse41 avx2),propia)
NIVEL_sse2 := -DRUTA=sse2
NIVEL_sse41 := -march=x86-64-v2 -mpclmul -DRUTA=sse41
NIVEL_avx2 := -march=x86-64-v3 -mpclmul -DRUTA=avx2
UOBJ := $(B)/u_comprimir.o $(B)/u_leer.o $(RUTAS:%=$(B)/u_ruta_%.o)
NOBJ := $(addprefix $(B)/,nucleo.o filtros.o afines.o afin_corto.o Flujo.o lector.o) $(UOBJ)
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
$(B)/u_ruta_%.o: codec/unidades/lector/ruta.cpp | $(B)
	$(CXX) -std=c++20 -O2 -fno-exceptions -fno-rtti -fno-threadsafe-statics -w -MMD -MP $(EXTRA) $(NIVEL_$*) -c $< -o $@
$(B)/u_comprimir.o: codec/unidades/comprimir.cpp | $(B)
	$(CXX) $(OPC) $(TOPE) -fno-threadsafe-statics -c $< -o $@
$(B)/u_leer.o: codec/unidades/leer.cpp | $(B)
	$(CXX) $(OPC) -c $< -o $@
$(B)/libjunco.a: $(NOBJ) $(ZOBJ)
	rm -f $@ && ar rcs $@ $^
$(B)/junco: $(B)/junco.o $(B)/libjunco.a
	$(CXX) $(EXTRA) $^ -pthread -o $@
# Pruebas. `probar` tarda menos de dos minutos; `probar-rutas` recompila sin SIMD y para x86-64; `fuzz` dura SEGUNDOS.
comma := ,
SEGUNDOS ?= 900
SEMILLA ?= 1000
VARIANTES ?= $(shell getconf _NPROCESSORS_ONLN)
# El binario «cuidadoso» frena ante cualquier comportamiento indefinido. AddressSanitizer no arranca en esta versión de macOS.
ifeq ($(UNAME),Darwin)
CUIDADO := -O1 -g1 -fsanitize=undefined -fno-sanitize-recover=undefined -D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE
else
# Con g++ los dos comprobadores juntos tardan unas 200 veces más que cada uno: ahí va sólo AddressSanitizer.
CUIDADO := -O1 -g1 -fsanitize=address$(if $(findstring clang,$(shell $(CXX) --version 2>/dev/null)),$(comma)undefined -fno-sanitize-recover=undefined) -D_GLIBCXX_ASSERTIONS
endif
.PHONY: binarios-de-prueba cuidadoso preparar-pruebas probar-rutas probar-formato fuzz
$(B)/prueba_%: pruebas/%.cpp pruebas/senales.hpp $(B)/libjunco.a
	$(CXX) $(OPC) $< $(B)/libjunco.a -pthread -o $@
binarios-de-prueba: $(B)/junco $(B)/prueba_biblioteca $(B)/prueba_danio $(B)/prueba_medidor
cuidadoso:
	@$(MAKE) --no-print-directory B=$(B)/cuidadoso EXTRA="$(EXTRA) $(CUIDADO)" binarios-de-prueba
preparar-pruebas: binarios-de-prueba cuidadoso
probar:
	@$(MAKE) --no-print-directory -j$(VARIANTES) preparar-pruebas
	python3 pruebas/probar.py $(B)
probar-rutas: binarios-de-prueba
	python3 pruebas/probar.py $(B) --rutas escalar & uno=$$!; python3 pruebas/probar.py $(B) --rutas x86; dos=$$?; wait $$uno && exit $$dos
# El lector en Python, escrito desde docs/, contra el de C++.
probar-formato: codec
	python3 pruebas/formato.py . $(B)/formato
fuzz:
	@$(MAKE) --no-print-directory -j$(VARIANTES) preparar-pruebas
	python3 pruebas/probar.py $(B) --fuzz $(SEGUNDOS) --semilla $(SEMILLA)
limpiar:
	rm -rf $(B)
-include $(wildcard $(B)/*.d)
graficos:
	python3 herramientas/graficos.py

ifeq ($(UNAME),Darwin)
include app/app.mk
endif

#!/bin/sh
# Uso: sh compilar.sh [neon] [escalar] [x86]. Deja construido/escribir_<ruta> y construido/leer_<ruta>.
set -e; cd "$(dirname "$0")"; mkdir -p construido
export CPLUS_INCLUDE_PATH="$(xcrun --sdk macosx --show-sdk-path)/usr/include/c++/v1"
C="-std=c++20 -fno-exceptions -fno-rtti -fno-threadsafe-statics -Wall -Wno-unused-function"
E="$C -O3 -ffp-contract=off -fconstexpr-steps=100000000"; L="$C -O2 -Wno-missing-braces"
S="-DSIN_SIMD -fno-vectorize -fno-slp-vectorize"
for r in ${*:-neon escalar x86}; do case $r in
 neon) clang $E -mcpu=apple-m1 escritor/unidades57.cpp -o construido/escribir_neon
       clang $L -mcpu=apple-m1 -DRUTA=neon lector/ruta.cpp lector/leer45.cpp -o construido/leer_neon;;
 escalar) clang $E $S -mno-implicit-float escritor/unidades57.cpp -o construido/escribir_escalar
       clang $L $S -U__aarch64__ -U__ARM_NEON -U__ARM_NEON__ -DRUTA=escalar lector/ruta.cpp lector/leer45.cpp -o construido/leer_escalar;;
 x86) X="$L -arch x86_64"
       clang $E -arch x86_64 -march=x86-64 escritor/unidades57.cpp -o construido/escribir_x86
       clang $X -march=x86-64 -DRUTA=sse2 -c lector/ruta.cpp -o construido/sse2.o
       clang $X -march=x86-64-v2 -mpclmul -DRUTA=sse41 -c lector/ruta.cpp -o construido/sse41.o
       clang $X -march=x86-64-v3 -mpclmul -DRUTA=avx2 -c lector/ruta.cpp -o construido/avx2.o
       clang $X lector/leer45.cpp construido/sse2.o construido/sse41.o construido/avx2.o -o construido/leer_x86;;
 *) echo "Ruta desconocida: $r" >&2; exit 1;;
esac; done

#!/usr/bin/env python3
"""Lector de referencia de .petal en Python puro.

Uso: lector_referencia.py [--bitacora] [--etiquetas] entrada.petal salida.wav
     lector_referencia.py --verificar construido/junco obra.wav [otra.wav …]

Lee los dos formatos: el compacto, en este archivo y a partir de docs/FORMAT-COMPACT.md,
y el de unidades, en lector_unidades.py y a partir de docs/FORMAT-UNITS.md. No comparte
código con el códec en C++. Cada sección cita el apartado (§) que implementa. Busca claridad, no
velocidad. Sólo usa la biblioteca estándar.

--bitacora  imprime por stderr, en JSON, cuántas veces se ejerció cada rama.
--etiquetas imprime por stdout las etiquetas (los valores binarios, sólo el largo).
--verificar comprime cada WAV con cinco perfiles, con y sin etiquetas, y compara
            este lector con `junco leer` byte por byte. Imprime las ramas ejercidas.
"""
import json
import math
import os
import struct
import subprocess
import sys
import tempfile
import zlib
from collections import Counter
from operator import mul

BITACORA = Counter()
anotar = BITACORA.update  # anotar(['rama'])


class ErrorPetal(Exception):
    """El archivo está dañado o usa algo que este formato no admite."""


def exigir(condicion, mensaje):
    if not condicion:
        raise ErrorPetal(mensaje)


def no_emitida(que):
    raise ErrorPetal(que + ': rama que los perfiles compactos no emiten (Anexo B)')


# ------------------------------------------------------------- §1 Convenciones
M32 = 0xffffffff


def con_signo(x, bits):
    """Los `bits` bajos de x, como entero en complemento a dos."""
    x &= (1 << bits) - 1
    return x - (1 << bits) if x >> (bits - 1) else x


def zigzag_inverso(z):
    return (z >> 1) ^ -(z & 1)


def dividir(a, b):
    """División entera truncada hacia cero, como la de C (// de Python trunca hacia abajo)."""
    q = abs(a) // abs(b)
    return -q if (a < 0) != (b < 0) else q


class Datos:
    """Cursor sobre los bytes del archivo."""

    def __init__(self, b):
        self.b, self.i = b, 0

    def tomar(self, n):
        exigir(self.i + n <= len(self.b), 'el archivo está incompleto')
        self.i += n
        return self.b[self.i - n:self.i]

    def u32(self):
        return int.from_bytes(self.tomar(4), 'little')


def descomprimir(b, maximo, exacto=True):
    """Un flujo zlib que tiene que ocupar b entero y dar como mucho `maximo` bytes."""
    z = zlib.decompressobj()
    try:
        r = z.decompress(b, maximo + 1)
    except zlib.error as e:
        raise ErrorPetal('flujo zlib dañado: %s' % e)
    exigir(z.eof and not z.unused_data and not z.unconsumed_tail and
           (len(r) == maximo if exacto else 0 < len(r) <= maximo), 'flujo zlib de largo inválido')
    return r


# ------------------------------------------------- §5 Residuos: flujo TA2
# Tablas del Anexo A, con el mismo texto que la especificación.
TABLAS = '''
0: 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16
1: = 0
2: = 0
3: = 0
4: = 0
5: = 0
6: = 0
7: = 0
8: = 0
9: 512 384 256 128|384 895 256|640 384 256|||||||||||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
10: 382 330 455 66 9|506 423 368 43 2|466 329 438 35 4|65 71 53 17|7 4 22|||||||||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
11: 347 325 345 62 46 1|347 325 316 108 41 7 1|344 311 447 108 58 1|53 122 92 43 16 2|41 45 91 19 23|1 4 1|0 2|||||||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
12: 412 342 238 141 73 33 13 5 2 1 1 1 1|343 289 205 123 64 29 12 4 2 1 1 1 1|239 205 149 92 49 23 10 4 1 1 1 1 1|142 123 92 59 33 16 7 3 1 1 1 1|73 64 49 33 19 10 4 2 1 1 1 1|33 29 23 16 10 5 3 1 1 1 1 1|13 12 10 7 4 3 1 1 1 1 1 1|5 4 4 3 2 1 1 1 1 1 1|2 2 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1|1 1 1 1 1 1 1|1 1 1|||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
13: 296 260 200 137 84 47 24 11 5 2 1 1 1 1 1|260 229 178 123 76 43 22 10 5 2 1 1 1 1 1|200 178 141 100 62 35 18 9 4 2 1 1 1 1 1|137 123 99 72 46 27 14 7 3 1 1 1 1 1 1|84 76 63 46 31 18 10 5 2 1 1 1 1 1|47 43 35 27 18 11 7 3 2 1 1 1 1 1|24 22 18 14 10 6 4 2 1 1 1 1 1 1|11 10 9 7 5 3 2 1 1 1 1 1 1|5 5 4 3 2 2 1 1 1 1 1 1 1|2 2 2 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1|1 1 1 1|0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
14: 211 192 160 121 85 56 34 19 11 5 3 1 1 1 1 1|192 176 147 112 79 52 32 18 10 5 3 1 1 1 1 1|159 147 124 96 69 45 28 16 9 5 2 1 1 1 1 1|121 112 96 76 55 36 23 13 7 4 2 1 1 1 1 1|85 79 69 55 40 27 18 10 6 3 2 1 1 1 1 1|56 52 45 36 27 19 12 8 4 2 1 1 1 1 1 1|34 32 28 23 17 12 8 5 3 2 1 1 1 1 1 1|19 18 16 13 10 7 5 3 2 1 1 1 1 1 1 1|11 10 9 7 6 4 3 2 1 1 1 1 1 1 1|5 5 5 4 3 2 2 1 1 1 1 1 1 1 1|3 3 2 2 2 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 0 0 0 0 0 0 0 2
15: 572 442 269 131 53 18 6 2 1 1 1|442 350 218 108 45 16 5 1 1 1 1|268 217 141 73 31 11 4 1 1 1 1|131 108 73 41 18 7 2 1 1 1 1|53 44 31 18 9 4 1 1 1 1|18 16 11 7 4 2 1 1 1 1|6 5 4 2 1 1 1 1 1 1|2 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1|1 1 1 1 1 1 1|1 1 1 1 1|||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
16: = 0
17: = 0
18: 3984 28 20 0 0 0 0 1 0 1|25 5 1 1|23 1 3|0 1|1|||||||||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
19: 3680 96 76 2 1|107 25 4 1 1|73 4 18 1 1|1 1|2 0 1|||||||||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
20: 3352 158 147 2 2|166 51 9 0 1|139 10 41 1 1|2 4 1 0 1|3 1 3|||||||||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
21: 2982 223 218 4 4 1 0 0 1 0 0 0 1|213 78 28 1 3|195 28 79 2 2 0 0 1 1|4 4 2 1 1|6 1 4 1 1|1 1|1 1||1|||||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
22: 2240 385 366 4 4 1|389 92 59 2 2 0 1|376 66 82 3 1|4 3 1 1 1|3 1 2 1 1|0 0 0 0 1|1 0 1||0 1|||||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
23: 1898 432 432 5 5 1 1|434 114 90 2 2 0 1|433 89 119 2 2 1 1|4 3 1 1 1 1|5 1 3 1 1|1 0 1 0 0 1|1 1 1||1 1||1|||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
24: 1412 471 466 16 16 1 1|469 185 153 8 6 1 1|466 152 184 5 7 1 1|16 8 5 1 1 0 1|15 5 8 1 1|1 1 1 0 1|1 1 1 1||1|||||0 0 0 0 1|0 1|0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
25: 1021 444 443 48 47 1 1 1|445 233 196 28 23 1 1 0 1|446 196 226 22 26 1 1 1 1|47 29 22 4 3 1 1 1 0 0 1|47 22 28 3 4 1 1|1 1 1 1 1 1 1 0 1|1 1 1 1 1 1 1|1 0 1 0 1|1 1 1 1 0 1 0 0 0 1||0 0 1||||0 1|0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
26: 744 408 407 74 74 5 5 1 1 1|405 249 218 51 38 3 3 1 1 1 1|409 218 250 39 48 3 3 1 1 1|72 51 41 12 8 1 1 1 1|72 42 49 8 12 1 1 1 1 0 0 1|5 3 3 1 1 1 1 0 1|4 3 3 1 1 1 1 1 1|1 1 1 1 1 1 1 1|1 1 1 1 1 1 0 1 0 1|0 0 1 0 1|1 1||0 1 0 0 0 1||1|0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
27: 542 344 345 99 97 13 12 1 1 1 1|344 240 220 72 61 10 9 1 1 1 1 0 1|345 220 241 63 72 9 10 1 1 1 1|99 71 62 25 19 4 3 1 1 1 1 0 1|98 63 71 20 25 3 4 1 1 1 1 1|13 10 9 4 3 1 1 1 1 0 1|13 9 10 3 4 1 1 1 1 1 0 1|1 1 1 1 1 1 1 1 1 0 1|1 1 1 1 1 1 1 1 1 1 1 0 1|1 1 1 0 1 0 1|1 1 1 1 1 1 1 1|1 0 1 0 0 0 1|1 1 0 1 0 1 0 0 0 1|1 0 1|1 1|0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 2
28: 656 377 217 106 59 26 15 7 4 2 2 1 1 1 1 1|381 277 169 87 48 22 12 6 4 2 1 1 1 1 1 1|217 169 120 64 40 18 11 5 3 2 1 1 1 1 1 1|106 87 64 40 25 13 8 4 3 2 1 1 1 1 1 1|58 48 40 24 18 9 6 3 2 1 1 1 1 1 1 1|26 22 18 13 9 6 4 3 2 1 1 1 1 1 1 1|15 12 11 8 6 4 3 2 1 1 1 1 1 1 1 1|7 6 5 4 3 3 2 1 1 1 1 1 1 1 1 1|4 4 3 3 2 2 1 1 1 1 1 1 1 1 1 1|2 2 2 2 2 1 1 1 1 1 1 1 1 1 1 1|2 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 15
29: 1377 560 185 58 20 8 4 2 1 1 1 1 1 1 1 1|561 316 122 42 15 7 3 1 1 1 1 1 1 1 1 1|185 122 60 25 11 5 2 1 1 1 1 1 1 1 1 1|58 42 25 13 7 3 2 1 1 1 1 1 1 1 1 1|20 15 11 7 4 2 1 1 1 1 1 1 1 1 1 1|8 7 5 3 2 1 1 1 1 1 1 1 1 1 1|4 3 2 2 1 1 1 1 1 1 1 1 1 1|2 2 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1|1 1 1 1 1 0 0 0 0 0 0 0 0 0 0 2
30: 1087 512 206 78 30 13 6 3 2 1 1 1 1 1 1 1|513 322 148 59 24 10 5 3 1 1 1 1 1 1 1 1|207 148 81 37 17 8 4 2 1 1 1 1 1 1 1 1|78 60 37 21 11 5 3 2 1 1 1 1 1 1 1 1|29 24 17 11 6 4 2 1 1 1 1 1 1 1 1 1|13 10 8 6 4 2 2 1 1 1 1 1 1 1 1 1|6 5 4 3 2 2 1 1 1 1 1 1 1 1 1 1|3 3 2 2 1 1 1 1 1 1 1 1 1 1 1 1|2 2 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 0 0 1|1 1 1 1 1 1 1 1 1 1 0 0 0 0 0 4
31: 862 452 214 95 42 19 9 5 3 2 1 1 1 1 1 1|456 309 161 75 34 16 8 4 2 2 1 1 1 1 1 1|215 162 98 51 25 12 6 4 2 1 1 1 1 1 1 1|95 75 51 30 17 9 5 3 2 1 1 1 1 1 1 1|41 34 24 16 10 6 4 2 1 1 1 1 1 1 1 1|19 16 12 9 6 4 3 2 1 1 1 1 1 1 1 1|9 8 6 5 4 2 2 1 1 1 1 1 1 1 1 1|5 4 4 3 2 2 1 1 1 1 1 1 1 1 1 1|3 3 2 2 1 1 1 1 1 1 1 1 1 1 1 1|2 2 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 0 1 8
LARGO: 1 435 392 386 338 227 269
DELTA: 248 133 83 59 43 35 26 19 14 10 7 5 4 3 3 2 2 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 2 3 4 5 8 11 16 22 27 28 33 35 39 40 32 27 24 24 25 22 18 14 11 8 6 5 4 3 2 2 2 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 2 3 4 6 8 12 19 29 43 63 103 160 203
ESTRECHAR: 0 0 0 0 0 0 0 0 0 0 0 0 1 1 1 0 0 0 0 0 0 0 0 0 0 0 0 0 1 0 0 0
'''


def leer_tablas():
    filas, otras = [], {}
    for linea in TABLAS.strip().split('\n'):
        nombre, v = linea.split(':')
        if v.strip().startswith('='):
            filas.append(filas[int(v.strip()[1:])])
        elif nombre.isdigit():
            f = []
            for grupo in v.split('|'):
                g = [int(x) for x in grupo.split()]
                f += g + [0] * (16 - len(g))
            filas.append(f)
        else:
            otras[nombre] = [int(x) for x in v.split()]
    return filas, otras


def tabla_inversa(frecuencias, total):
    """§5.1: para cada ranura, (símbolo, frecuencia, ranura − comienzo)."""
    t = []
    for simbolo, f in enumerate(frecuencias):
        t += [(simbolo, f, j) for j in range(f)]
    assert len(t) == total
    return t


MASAS, _otras = leer_tablas()
PAREJAS = [tabla_inversa(f, 4096) for f in MASAS]
LARGOS = tabla_inversa(_otras['LARGO'], 2048)
DELTA = tabla_inversa(_otras['DELTA'], 2048)
ESTRECHAR = _otras['ESTRECHAR']
L0 = 1 << 31


def leer_ta2(w, n):
    """§5.2: w son las palabras u32 del flujo; devuelve n residuos."""
    cola = n & 15
    exigir(len(w) >= 9 + cola, 'flujo TA2 incompleto')
    if w[0] & 0xffffff00 != 0x54413200:
        no_emitida('flujo de residuos distinto de TA2')
    fin = len(w) - cola
    codigo = w[0] & 255
    estado = [w[1 + 2 * k] | w[2 + 2 * k] << 32 for k in range(4)]
    exigir(all(L0 <= x < 1 << 63 for x in estado), 'estado rANS inválido')
    p = 9
    w0 = w[:fin] + [0] * 3  # las lecturas de más se detectan comparando p con fin
    salida = []
    n -= cola
    exigir(n or not codigo, 'escala TA2 sin muestras')

    def simbolo(tabla):  # §5.1, siempre con el estado 0 y 11 bits
        nonlocal p
        x = estado[0]
        s, f, j = tabla[x & 2047]
        x = (x >> 11) * f + j
        if x < L0:
            exigir(p < fin, 'flujo TA2 truncado')
            x = x << 32 | w0[p]
            p += 1
        estado[0] = x
        return s

    while len(salida) < n:
        m = 16 << simbolo(LARGOS)
        exigir(m <= n - len(salida), 'tramo TA2 demasiado largo')
        anotar(['ta2.largo_%d' % m])
        if codigo == 126:  # §5.3: todo cero
            anotar(['ta2.ceros'])
            salida += [0] * m
        elif codigo == 127:  # §5.3: muestras literales
            anotar(['ta2.literal'])
            exigir(fin - p >= m, 'literales TA2 incompletos')
            salida += [con_signo(v, 32) for v in w0[p:p + m]]
            p += m
        else:
            s = codigo & 127
            exigir(s <= 100, 'escala TA2 inválida')
            fila = (codigo >> 7) * 16 + (s if s < 12 else 12 + (s & 3))
            k = (0 if s < 8 else (s - 8) >> 2) - ESTRECHAR[fila]
            anotar(['ta2.fila_%02d' % fila, 'ta2.k_%02d' % k])
            tabla = PAREJAS[fila]
            r = k if k < 10 else 0
            mascara, r2 = (1 << r) - 1, 2 * r
            t = min(128, m)
            for _ in range(m // t):
                if k >= 10:  # §5.5: los bits bajos van aparte y adelante
                    bajos = p
                    p += (t * k + 31) // 32
                    exigir(p <= fin, 'columnas TA2 incompletas')
                z = []
                for i in range(t // 2):  # §5.4: parejas, rotando los cuatro estados
                    x = estado[i & 3]
                    b = x & (1 << r2) - 1
                    x >>= r2
                    par, f, j = tabla[x & 4095]
                    x = (x >> 12) * f + j
                    if x < L0:
                        x = x << 32 | w0[p]
                        p += 1
                    if par == 255:
                        anotar(['ta2.escape'])
                        u, v = w0[p] & 65535, w0[p] >> 16
                        p += 1
                    else:
                        u, v = par & 15, par >> 4
                    exigir(p <= fin, 'parejas TA2 truncadas')
                    estado[i & 3] = x
                    z += (u << r | b & mascara, v << r | b >> r)
                if k >= 10:
                    z = [(a << k | b) & M32 for a, b in zip(z, columnas(w0, bajos, k, t))]
                salida += [(a >> 1) ^ -(a & 1) for a in z]
        if len(salida) < n:
            codigo = (codigo + simbolo(DELTA)) & 255
    exigir(p == fin and estado == [L0] * 4, 'el flujo TA2 no termina donde corresponde')
    if cola:
        anotar(['ta2.cola'])
    return salida + [con_signo(v, 32) for v in w[fin:]]


def columnas(w, p, k, t):
    """§5.5: t valores de k bits. Con t = 128 hay cuatro columnas entrelazadas."""
    m = (1 << k) - 1
    if t < 128:
        anotar(['ta2.columnas_corridas'])
        c = (t * k + 31) // 32
        v = sum(w[p + i] << 32 * i for i in range(c))
        exigir(v >> (t * k) == 0, 'relleno de columnas distinto de cero')
        return [v >> (k * i) & m for i in range(t)]
    anotar(['ta2.columnas_128'])
    v = [sum(w[p + 4 * i + c] << 32 * i for i in range(k)) for c in range(4)]
    return [v[i & 3] >> (k * (i >> 2)) & m for i in range(128)]


# ------------------------------------------------- §6 Predicción adaptativa
BLOQUE = 4096
Q12 = 4096


def acotar(x, a, b):
    return a if x < a else b if x > b else x


def escala(x):
    return acotar(x, -(1 << 22), 1 << 22)


def corregir(x, p):
    return con_signo(x + ((p + 2048) >> 12), 32)


def cruce_adaptativo(a, b, W, F, G):
    """§6.2: a y b son los residuos de los dos canales de un bloque, en su lugar."""
    xx = xy = yy = q = 0
    al_reves = False
    for i in range(0, len(a), W):
        j = min(i + W, len(a))
        if q:
            if al_reves:
                a[i:j] = [corregir(x, q * y) for x, y in zip(a[i:j], b[i:j])]
            else:
                b[i:j] = [corregir(y, q * x) for x, y in zip(a[i:j], b[i:j])]
        s = [escala(x) for x in a[i:j]]
        t = [escala(x) for x in b[i:j]]
        xx += sum(map(mul, s, s)) - (xx >> F)
        yy += sum(map(mul, t, t)) - (yy >> F)
        xy += sum(map(mul, s, t)) - (xy >> F)
        al_reves = xx < yy
        d = max(0, (xx | yy).bit_length() - 24)
        A, B, C = max(xx, yy) >> d, min(xx, yy) >> d, xy >> d
        q = 0
        if B and C * C * G > A * B:
            q = dividir(C * Q12, A) - dividir(B * Q12, G * C)
        if q:
            anotar(['causal.cruce_b_a' if al_reves else 'causal.cruce_a_b'])


def regresion(a):
    """§6.3: predicción de segundo orden, por tramos de 32, dentro de un bloque."""
    xx = x1 = x2 = q1 = q2 = 0
    u = v = 0  # las dos últimas muestras reconstruidas
    for i in range(0, len(a), 32):
        j = min(i + 32, len(a))
        e = [escala(v), escala(u)]
        for k in range(i, j):
            x = a[k]
            if q1 or q2:
                x = a[k] = corregir(x, q1 * u + q2 * v)
            v, u = u, x
            e.append(escala(x))
        s = e[2:]
        xx += sum(map(mul, s, s)) - (xx >> 2)
        x1 += sum(map(mul, s, e[1:])) - (x1 >> 2)
        x2 += sum(map(mul, s, e)) - (x2 >> 2)
        d = max(0, xx.bit_length() - 22)
        A = xx >> d
        B, C = acotar(x1 >> d, -A, A), acotar(x2 >> d, -A, A)
        q1 = q2 = 0
        if not A:
            continue
        den, num = A * A - B * B, C * A - B * B
        if den > A * A // 32:
            c = acotar(dividir(num * Q12, den), -4095, 4095)
            if c * c * 128 > Q12 * Q12:
                q2 = c - dividir(Q12 * Q12, 128 * c)
        if B * B * 128 > A * A:
            q1 = dividir(B * (Q12 - q2), A) - dividir(A * Q12, 128 * B)
        if q1 or q2:
            anotar(['causal.ar_activa'])


def concentracion(x):
    """§6.4: indicio calculado sobre las primeras 32 muestras, que la regresión no toca."""
    e = [escala(v) for v in x[:32]]
    a = sum(map(mul, e[2:], e[2:]))
    b = sum(map(mul, e[2:], e[1:]))
    c = sum(map(mul, e[2:], e))
    if a < 120:
        return 0
    d = max(0, a.bit_length() - 22)
    a >>= d
    b, c = acotar(b >> d, -a, a), acotar(c >> d, -a, a)
    return min(1024, (b * b + c * c) * 1024 // (a * a))


def causal_inverso(bloques, n, modo):
    """§6.5: bloques es una lista de [canal 0, canal 1], de hasta 4096 residuos cada uno."""
    anotar(['causal.modo_%d' % modo])
    if modo == 0:
        return
    if modo == 1:
        no_emitida('predicción adaptativa 1')
    exigir(modo <= 10, 'predicción adaptativa inválida')
    if modo in (2, 4, 5, 6):
        for a, b in bloques:
            cruce_adaptativo(a, b, 32, 2, 128)
    elif modo >= 7:
        for a, b in bloques:
            cruce_adaptativo(a, b, 16, 1, 8 if modo == 10 else 16)
    if modo in (5, 7, 10):
        return
    desde = 0
    if modo in (2, 4, 8) and n >= 8192:  # sólo la mitad de los agudos
        desde = ((n + 1) // 2 + 2047) // BLOQUE
    zona = bloques[desde:]
    if modo in (2, 6):
        elegidos = zona
    else:  # 3, 4, 8 y 9: de a tres bloques
        elegidos = []
        for i in range(0, len(zona), 3):
            c = [concentracion(x) for par in zona[i:i + 3] if len(par[0]) >= 32 for x in par]
            if c and sum(c) >= 110 * len(c):
                anotar(['causal.seleccion_si'])
                elegidos += zona[i:i + 3]
            else:
                anotar(['causal.seleccion_no'])
    for a, b in elegidos:
        regresion(a)
        regresion(b)


# ------------------------------------------------- §7 Bloques de predicción lineal
class Bits:
    """§7.1: bits del menos al más significativo, sobre las palabras de parámetros."""

    def __init__(self, w):
        self.v = sum(x << 32 * i for i, x in enumerate(w)) if len(w) < 64 else \
            int.from_bytes(struct.pack('<%dI' % len(w), *w), 'little')
        self.quedan = 32 * len(w)
        self.usados = 0

    def tomar(self, n):
        exigir(self.usados + n <= self.quedan, 'parámetros de bloque truncados')
        r = self.v >> self.usados & (1 << n) - 1
        self.usados += n
        return r

    def alinear(self):
        self.usados = (self.usados + 31) & ~31


def reflexion(q):
    """§7.4: índice de −127 a 127 → coeficiente de reflexión con 21 bits de fracción."""
    h = abs(q)
    b = (32 - h % 16) << (16 - h // 16) if h < 80 else (16 - h % 8) << (12 - (h - 80) // 8)
    v = (1 << 21) - b
    return -v if q < 0 else v


def leer_filtro(bits):
    """§7.3 y §7.4: devuelve los coeficientes directos, el primero el de x[t−1]."""
    n = bits.tomar(8)
    if n >= 128:
        no_emitida('predictor de diferencias fijas')
    exigir(n <= 96, 'orden de predictor inválido')
    anotar(['lpc.orden_%02d' % n])
    a = []
    for j in range(n):
        if j < 3:
            q = con_signo(bits.tomar(8), 8)
            exigir(q != -128, 'índice de reflexión inválido')
        else:
            m = 0
            while not bits.tomar(1):
                m += 1
                exigir(m <= 7, 'índice de reflexión inválido')
            q = zigzag_inverso((1 << m) + bits.tomar(m) - 1)
        c = reflexion(q)
        a = [u - ((c * v + (1 << 20)) >> 21) for u, v in zip(a, reversed(a))] + [c]
        exigir(all(-1 << 31 <= u < 1 << 31 for u in a), 'predictor fuera de rango')
    return a


def leer_arbol(bits, n, partible):
    """§7.2: lista de (largo, coeficientes) de un canal."""
    if partible and n > 512 and bits.tomar(1):
        anotar(['lpc.parte'])
        return leer_arbol(bits, n // 2, True) + leer_arbol(bits, n - n // 2, True)
    anotar(['lpc.hoja_%s' % (n if n in (512, 1024, 2048, 4096) else 'otra')])
    return [(n, leer_filtro(bits))]


CRUCE = (0, 1, 5, 13)


def cruce_estereo(bits, a, b):
    """§7.5: suma a los residuos del canal 1 un filtro de los del canal 0."""
    modo = bits.tomar(3)
    exigir(modo <= 4, 'cruce estéreo inválido')
    if modo == 4:
        no_emitida('cruce estéreo de 25 puntas')
    anotar(['cruce.modo_%d' % modo])
    if not modo:
        return
    s = bits.tomar(5)
    m = CRUCE[modo]
    q = [con_signo(bits.tomar(8), 8) for _ in range(m)]
    c, medio = m // 2, (1 << s) >> 1
    for i in range(c, len(a) - c):
        b[i] = con_signo(b[i] + ((sum(map(mul, q, a[i - c:i + c + 1])) + medio) >> s), 32)


def sintetizar(historia, e, arbol):
    """§7.6: agrega a `historia` (al menos 96 muestras previas) la señal de residuos e."""
    i = 0
    for n, a in arbol:
        k = len(a)
        a = a[::-1]
        for r in e[i:i + n]:
            if k:
                r += (sum(map(mul, a, historia[-k:])) + (1 << 20)) >> 21
            historia.append(con_signo(r, 32))
        i += n


# ------------------------------------------------- §8 Octavas
FILTRO = {104: (5164, -1590, 812, -451, 245, -122, 48, -10),
          16: (42014865, -12243580, 5574777, -2580604, 1076434, -366998, 86199, -6661)}


def vecinos(src, n, atraso, h):
    """Σ h[j]·(src[p−j] + src[p+j+1]) con p = i − atraso, repitiendo los extremos."""
    k, m = len(h), len(src)
    ext = [src[0]] * k + src + [src[-1]] * (k + 1)
    acc = [0] * n
    for j, c in enumerate(h):
        izq, der = k - atraso - j, k - atraso + j + 1
        acc = [s + c * (x + y) for s, x, y in zip(acc, ext[izq:izq + n], ext[der:der + n])]
    return acc


def unir_octava(bajo, alto, taps):
    h = FILTRO[taps]
    if taps == 104:  # 13 bits de fracción, resultado módulo 2^18
        s, ancho = 13, 18
    else:            # 26 bits de fracción, resultado módulo 2^24
        s, ancho = 26, 24
    mitad = 1 << s      # redondeo de >> (s+1)
    medio, tope, mod = 1 << (ancho - 1), (1 << ancho) - 1, 1 << s >> 1
    bajo = [((x - ((v + mitad) >> (s + 1)) + medio) & tope) - medio
            for x, v in zip(bajo, vecinos(alto, len(bajo), 1, h))]
    alto = [((x + ((v + mod) >> s) + medio) & tope) - medio
            for x, v in zip(alto, vecinos(bajo, len(alto), 0, h))]
    r = [0] * (len(bajo) + len(alto))
    r[0::2], r[1::2] = bajo, alto
    return r


def octavas_inversas(x, profundidad, taps):
    """§8: x es un canal con la banda más grave al comienzo."""
    n = len(x)
    if not profundidad or n < 2:
        return x
    a = n - n // 2
    return unir_octava(octavas_inversas(x[:a], profundidad - 1, taps), x[a:], taps)


# ------------------------------------------------- §4 Grupos
def leer_grupo(carga, n, paso):
    """§4: carga útil de un grupo → canales izquierdo y derecho (todavía sin repeticiones)."""
    control = int.from_bytes(carga[:4], 'little')
    if not control:  # §4.2
        anotar(['grupo.literal'])
        exigir(len(carga) == paso * n + 4, 'grupo literal de largo inválido')
        return desempacar(carga[4:], paso)
    if control & 255 == 0xfe or control & 255 == 0xfd:
        no_emitida('grupo con marca especial')
    exigir(len(carga) % 4 == 0, 'grupo de largo inválido')
    w = list(struct.unpack('<%dI' % (len(carga) // 4), carga))
    # §4.3
    nw = control >> 16
    exigir(1 <= nw < len(w), 'cabecera de grupo inválida')
    profundidad, base = control & 15, control >> 5 & 3
    if not control & 16 or control & 0x80 or control & 0xfc00 or nw == 1 or base > 1 or not control & 256:
        no_emitida('control de grupo %#x' % control)
    exigir(nw > 2, 'cabecera de grupo inválida')
    if profundidad != (6 if n >= 8192 else 0):
        no_emitida('profundidad de octavas %d' % profundidad)
    extra = w[1]
    taps, modo, marca = extra & 255, extra >> 8 & 255, extra >> 16
    if marca != 8:
        no_emitida('codificación de residuos %#x' % marca)
    if taps != (104 if paso == 4 else 16):
        no_emitida('filtro de octavas %d' % taps)
    exigir(modo <= 10, 'predicción adaptativa inválida')
    anotar(['grupo.base_%d' % base, 'grupo.profundidad_%d' % profundidad, 'grupo.taps_%d' % taps])
    j = 2
    comunes = 0
    if control & 512:
        exigir(base == 1 and nw > 3, 'escala común sin centro y diferencia')
        comunes = w[j]
        j += 1
        exigir(not comunes >> 10 and comunes & 31 <= 23 and comunes >> 5 <= 23, 'escala común inválida')
        anotar(['grupo.escala_comun'])
    # §4.4, pasos 1 a 7
    e = leer_ta2(w[nw:], 2 * n)
    bloques = []
    for i in range(0, n, BLOQUE):
        m = min(BLOQUE, n - i)
        bloques.append([e[2 * i:2 * i + m], e[2 * i + m:2 * i + 2 * m]])
    causal_inverso(bloques, n, modo)
    bits = Bits(w[j:nw])
    canal = [[0] * 96, [0] * 96]
    for a, b in bloques:
        arboles = [leer_arbol(bits, len(a), True) for _ in range(2)]
        cruce_estereo(bits, a, b)
        bits.alinear()
        sintetizar(canal[0], a, arboles[0])
        sintetizar(canal[1], b, arboles[1])
    exigir(bits.usados == bits.quedan, 'sobran parámetros de bloque')
    a, b = canal[0][96:], canal[1][96:]
    if base == 0:  # §7.7: centro y diferencia por bloque
        a, b = desde_centro(a, b)
    if profundidad:
        exigir(all(-1 << 23 <= x < 1 << 23 for c in (a, b) for x in c), 'banda fuera de rango')
        a, b = octavas_inversas(a, profundidad, taps), octavas_inversas(b, profundidad, taps)
    if base == 1:  # §9
        if comunes:
            p, q = comunes & 31, comunes >> 5
            a, b = [con_signo(x << p, 32) for x in a], [con_signo(x << q, 32) for x in b]
        a, b = desde_centro(a, b)
    return a, b


def desde_centro(m, s):
    """§9: r = m − (s >> 1), l = r + s, módulo 2^32."""
    r = [con_signo(x - (y >> 1), 32) for x, y in zip(m, s)]
    return [con_signo(x + y, 32) for x, y in zip(r, s)], r


# ------------------------------------------------- §10 Repeticiones
def leer_enlaces(refs):
    """§10.1: descriptores ya descomprimidos y parámetros."""
    exigir(len(refs) >= 2, 'tabla de repeticiones demasiado corta')
    c = refs[0]
    exigir(c & 15 <= 5, 'ventana de repeticiones inválida')
    ventana = {0: 1024, 1: 512, 2: 256, 3: 2048, 4: 4096, 5: 8192}[c & 15]
    f = c >> 4 & 3
    if not c & 64:
        no_emitida('repeticiones con redondeo simple')
    if c & 128:
        anotar(['rep.sin_zlib'])
        datos = refs[1:]
    else:
        anotar(['rep.zlib'])
        datos = descomprimir(refs[1:], 53248, exacto=False)
    anotar(['rep.ventana_%d' % ventana, 'rep.fundido_%d' % (1 << 2 * f + 2 if f else 0)])
    return datos, ventana, 1 << 2 * f + 2 if f else 0


def enlace(d, i, pos):
    """§10.2: un enlace → ([(demora, peso)], nueva posición en los datos)."""
    exigir(i < len(d), 'faltan datos de repeticiones')
    k, iguales = d[i] & 7, d[i] & 8
    exigir(d[i] < 16 and k <= 5 and (not iguales or k >= 2), 'enlace inválido')
    i += 1
    r = []
    for j in range(k):
        con_peso = not (j and iguales)
        exigir(i + 3 + 2 * con_peso <= len(d), 'faltan datos de repeticiones')
        demora = int.from_bytes(d[i:i + 3], 'little')
        exigir(0 < demora <= pos, 'la repetición no apunta al pasado')
        i += 3
        if con_peso:
            peso = int.from_bytes(d[i:i + 2], 'little', signed=True)
            exigir(abs(peso) <= 8191, 'peso fuera de rango')
            i += 2
        r.append((demora, peso))
    anotar(['rep.terminos_%d' % k] + (['rep.pesos_iguales'] if iguales else []))
    return r, i


def estimar(par, L, R, t):
    """§10.3: centro y diferencia estimados, con 12 bits de fracción."""
    r = []
    for c, terminos in enumerate(par):
        s = p = 0
        for demora, peso in terminos:
            i = t - demora
            s += peso * (L[i] - R[i] if c else L[i] + R[i])
            p += peso
        p = abs(p)
        if p != 2048 and abs(p - 2048) <= 4 and terminos:
            s = dividir(s * 2048, p)
        r.append(s)
    return r


def sumar_repeticiones(refs, a, b, L, R, paso):
    """§10.3 y §10.4: agrega el grupo a las listas L y R de toda la obra."""
    datos, ventana, fundido = leer_enlaces(refs)
    ancho = 8 * paso // 2
    pos, i = len(L), 0
    previo = [[], []]
    for desde in range(0, len(a), ventana):
        actual = []
        for _ in range(2):
            e, i = enlace(datos, i, pos + desde)
            actual.append(e)
        for t in range(min(ventana, len(a) - desde)):
            x, y = a[desde + t], b[desde + t]
            if t < fundido and (any(previo) or any(actual)):
                m, s = estimar(actual, L, R, pos + desde + t)
                m0, s0 = estimar(previo, L, R, pos + desde + t)
                m = m * (t + 1) + m0 * (fundido - 1 - t)
                s = s * (t + 1) + s0 * (fundido - 1 - t)
                h = 12 + fundido.bit_length() - 1
            elif any(actual):
                m, s = estimar(actual, L, R, pos + desde + t)
                h = 12
            else:
                m = s = 0
                h = 12
            L.append(con_signo(x + ((m + s + (1 << h - 1)) >> h), ancho))
            R.append(con_signo(y + ((m - s + (1 << h - 1)) >> h), ancho))
        previo = actual
    exigir(i == len(datos), 'sobran datos de repeticiones')


# ------------------------------------------------- §11 Metadatos de amplitud
def flotante(u):
    return struct.unpack('<f', struct.pack('<I', u))[0]


def a_binary32(x):
    """Redondeo de binary64 a binary32, al par en los empates."""
    return struct.unpack('<f', struct.pack('<f', x))[0]


def variable(leer_byte, maximo):
    """§11.1: entero de 7 bits por byte, el grupo menos significativo primero."""
    v = 0
    for i in range(maximo):
        b = leer_byte()
        v |= (b & 127) << 7 * i
        if b < 128:
            exigir(v <= M32, 'entero variable excesivo')
            return v
    raise ErrorPetal('entero variable demasiado largo')


def niveles_ocupados(mapa, base, cantidad):
    """Índices de los bits en uno; el bit i está en el byte i // 8, posición i % 8."""
    v = int.from_bytes(mapa[base // 8:(base + cantidad) // 8], 'little')
    r = []
    while v:
        b = v & -v
        r.append(b.bit_length() - 1)
        v ^= b
    return r


class MapaCuartos:
    """§11.2: indicador 1."""

    def __init__(self, meta, n):
        anotar(['meta.cuartos'])
        bloques = (n + 4095) // 4096
        exigir(len(meta) > bloques, 'mapa de cuartos truncado')
        self.mascara = meta[:bloques]
        exigir(max(self.mascara) <= 1, 'máscara de cuartos inválida')
        anotar(['meta.cuartos_mascara_%d' % v for v in self.mascara])
        mapa = descomprimir(meta[bloques:], 1 << 22)
        self.tabla = []
        for c in range(2):
            t = {}
            for j in range(4096):
                ocupados = niveles_ocupados(mapa, (c << 24) + 4096 * j, 4096)
                faltan, previo = len(ocupados), -1
                exigir(faltan <= 1024, 'mapa de cuartos inválido')
                for o in ocupados:
                    previo = min(max((o + 2) // 4, previo + 1), 1024 - faltan)
                    t[1024 * j + previo - (1 << 21)] = 4096 * j + o - (1 << 23)
                    faltan -= 1
            self.tabla.append(t)

    def restaurar(self, canales, pos):
        for i in range(0, len(canales[0]), 4096):
            if self.mascara[(pos + i) // 4096]:
                for t, x in zip(self.tabla, canales):
                    y = x[i:i + 4096]
                    exigir(all(-1 << 21 <= v < 1 << 21 for v in y), 'nivel fuera de rango')
                    x[i:i + 4096] = [t.get(v, 4 * v) for v in y]


class Rejilla:
    """§11.3: indicador 2."""

    def __init__(self, meta, n):
        anotar(['meta.rejilla'])
        exigir(30 < len(meta) and meta[:4] == b'PG01' and n <= 500000000 and
               int.from_bytes(meta[4:8], 'little') == n and
               int.from_bytes(meta[26:30], 'little') == zlib.crc32(meta[:26]), 'rejilla inválida')
        self.g = []
        for c in range(2):
            a, b, piso = struct.unpack('<IIB', meta[8 + 9 * c:17 + 9 * c])
            uno, max32 = 0x3f800000, 0x42000000
            exigir(uno <= a <= max32 and uno <= b <= max32 and piso <= 1 and
                   flotante(a) * flotante(b) <= 32, 'ganancia de rejilla inválida')
            self.g.append(([a] if b == uno else [a, b], piso))
            anotar(['meta.rejilla_pasos_%d' % (1 + (b != uno)), 'meta.rejilla_piso_%d' % piso])
        # Como mucho 3 bytes por bloque y 4 por muestra.
        self.b = descomprimir(meta[30:], 3 * (n // 4096 + 1) + 8 * n, exacto=False)
        self.i = 0

    def byte(self):
        exigir(self.i < len(self.b), 'mapa de excepciones truncado')
        self.i += 1
        return self.b[self.i - 1]

    @staticmethod
    def par(n, k):
        """n / 2^k redondeado al par más cercano."""
        return n if not k else (n + (1 << k - 1) - 1 + (n >> k & 1)) >> k

    def paso(self, x, g, piso):
        p = abs(x) * (g & 0x7fffff | 0x800000)
        d = max(0, p.bit_length() - 24)
        p = self.par(p, d) << d  # el producto en binary32
        s = 150 - (g >> 23)
        if piso:
            return -((p + (1 << s) - 1) >> s) if x < 0 else p >> s
        return -self.par(p, s) if x < 0 else self.par(p, s)

    def restaurar(self, canales, pos):
        for i in range(0, len(canales[0]), 4096):
            m = min(4096, len(canales[0]) - i)
            k = variable(self.byte, 3)
            exigir(k <= 2 * m + 1, 'demasiadas excepciones')
            if not k:
                anotar(['meta.rejilla_bloque_directo'])
                continue
            anotar(['meta.rejilla_bloque_escalado'])
            for x, (ganancias, piso) in zip(canales, self.g):
                y = x[i:i + m]
                exigir(all(-1 << 23 <= v < 1 << 23 for v in y), 'nivel fuera de rango')
                for g in ganancias:
                    y = [self.paso(v, g, piso) for v in y]
                x[i:i + m] = y
            j = -1
            for _ in range(k - 1):
                w = variable(self.byte, 3)
                j += 1 + (w >> 2)
                exigir(j < 2 * m, 'excepción fuera del bloque')
                e = self.byte() + 2 if w & 2 else 1
                anotar(['meta.rejilla_excepcion_%s' % ('larga' if w & 2 else 'corta')])
                canales[j & 1][i + j // 2] += -e if w & 1 else e

    def terminar(self):
        exigir(self.i == len(self.b), 'sobran excepciones')


class Alfabeto:
    """§11.4: indicador 3."""

    def __init__(self, meta, n):
        anotar(['meta.alfabeto'])
        exigir(len(meta) > 12 and meta[:4] == b'RA01', 'alfabeto inválido')
        self.ancho = struct.unpack('<II', meta[4:12])
        mapa = descomprimir(meta[12:], 1 << 22)
        self.tabla = []
        for c, ancho in enumerate(self.ancho):
            exigir(ancho <= 3640, 'ancho de alfabeto inválido')
            anotar(['meta.alfabeto_canal_%s' % ('activo' if ancho else 'directo')])
            t = {}
            for j in range(4096 if ancho else 0):
                ocupados = niveles_ocupados(mapa, (c << 24) + 4096 * j, 4096)
                faltan, previo = len(ocupados), -1
                exigir(faltan <= ancho, 'más niveles que lugares')
                for o in ocupados:
                    previo = min(max((o * ancho + 2048) // 4096, previo + 1), ancho - faltan)
                    t[(j - 2048) * ancho + previo] = 4096 * j + o - (1 << 23)
                    faltan -= 1
            self.tabla.append(t)

    def restaurar(self, canales, pos):
        for c, ancho in enumerate(self.ancho):
            if ancho:
                x, t, tope = canales[c], self.tabla[c], 2048 * ancho
                exigir(all(-tope <= v < tope for v in x), 'índice de alfabeto inválido')
                x[:] = [t.get(v, 0) for v in x]


class Afin:
    """§11.5: indicador 8 con PCM de 24 bits."""

    def __init__(self, meta, n):
        anotar(['meta.afin'])
        exigir(len(meta) > 4 and n <= 500000000, 'mapa afín incompleto')
        largo = int.from_bytes(meta[:4], 'little')
        exigir(36 < largo <= n // 4 + 4, 'mapa afín de largo inválido')
        b = self.b = descomprimir(meta[4:], largo)
        exigir(b[:4] == b'PA01' and int.from_bytes(b[4:8], 'little') == n and
               int.from_bytes(b[-4:], 'little') == zlib.crc32(b[:-4]), 'mapa afín dañado')
        g, h, k, f0, f1, periodo = struct.unpack('<5fI', b[8:32])
        exigir(1 <= g <= 32 and .5 <= h <= 1 and 1 <= k <= 8 and 1.1 <= g * h * k <= 32 and
               abs(f0) <= 1 and abs(f1) <= 1 and 1 <= periodo <= 256, 'modelo afín inválido')
        self.g, self.h, self.k, self.fase = g, h, k, (f0, f1)
        self.i, self.fin = 32, len(b) - 4
        usa = [self.byte() for _ in range(periodo)]
        exigir(max(usa) == 1, 'máscara afín inválida')
        anotar(['meta.afin_periodo_%s' % ('uno' if periodo == 1 else 'mayor')])
        self.canal = [self.leer_canal(usa, n) for _ in range(2)]
        exigir(self.i == self.fin, 'sobran datos del mapa afín')
        self.memoria = ({}, {})

    def byte(self):
        exigir(self.i < self.fin, 'mapa afín truncado')
        self.i += 1
        return self.b[self.i - 1]

    def u32(self):
        return sum(self.byte() << 8 * j for j in range(4))

    def leer_canal(self, usa, n):
        limite, largo = self.u32(), self.u32()
        exigir(1 <= limite <= 8388608, 'límite afín inválido')
        fin = self.i + largo
        extras, u = set(), -1
        while self.i < fin:
            u += 1 + variable(self.byte, 5)
            exigir(u <= 2 * limite and not usa[(u - limite) % len(usa)], 'nivel adicional inválido')
            extras.add(u)
        exigir(self.i == fin, 'niveles adicionales truncados')
        if extras:
            anotar(['meta.afin_niveles_extra'])
        niveles = [u - limite for u in range(2 * limite + 1)
                   if usa[(u - limite) % len(usa)] or u in extras]
        cero = sum(1 for u in niveles if u < 0)
        fin = self.u32()
        fin += self.i
        errores, par = {}, 0
        while self.i < fin:
            par += variable(self.byte, 5)
            e = variable(self.byte, 5)
            exigir(par < n and 1 <= e <= 2048, 'excepción afín inválida')
            errores[par] = -((e + 1) // 2) if e & 1 else e // 2
            par += 1
        exigir(self.i == fin, 'excepciones afines truncadas')
        if errores:
            anotar(['meta.afin_excepciones'])
        return niveles, cero, errores

    def nivel(self, u, fase):
        s = u + fase  # binary64; con el error de abajo se redondea una sola vez a binary32
        v = s - u
        resto = (u - (s - v)) + (fase - v)
        if resto and not struct.unpack('<q', struct.pack('<d', s))[0] & 1:
            s = math.nextafter(s, math.inf if resto > 0 else -math.inf)
        v = float(math.trunc(a_binary32(a_binary32(s) * self.g)))
        w = float(math.trunc(a_binary32(v * self.h)))
        return math.trunc(a_binary32(w * self.k))

    def restaurar(self, canales, pos):
        for c, x in enumerate(canales):
            niveles, cero, errores = self.canal[c]
            memoria = self.memoria[c]
            for i, v in enumerate(x):
                v += cero
                if v not in memoria:
                    exigir(0 <= v < len(niveles), 'índice afín inválido')
                    memoria[v] = self.nivel(niveles[v], self.fase[c])
                x[i] = memoria[v] + errores.get(pos + i, 0)


class Densidad:
    """§11.6: indicador 8 con PCM de 16 bits."""

    def __init__(self, meta, n):
        anotar(['meta.densidad'])
        exigir(len(meta) > 12 and meta[:4] == b'PA61', 'mapa de densidad inválido')
        pendientes = struct.unpack('<II', meta[4:12])
        mapa = descomprimir(meta[12:], 16384)
        self.tabla = []
        for c, pendiente in enumerate(pendientes):
            exigir(1 <= pendiente <= 65536, 'pendiente inválida')
            anotar(['meta.densidad_pendiente_%s' % ('uno' if pendiente == 65536 else 'menor')])
            ocupados = [v - 32768 for v in niveles_ocupados(mapa, 65536 * c, 65536)]
            t = {}
            for negativo in (False, True):
                previo = -1
                for j in sorted(-1 - v if negativo else v for v in ocupados if (v < 0) == negativo):
                    previo = max(previo + 1, (j * pendiente + 32768) >> 16)
                    exigir(previo <= j, 'mapa de densidad inválido')
                    t[-1 - previo if negativo else previo] = -1 - j if negativo else j
            self.tabla.append(t)

    def restaurar(self, canales, pos):
        for t, x in zip(self.tabla, canales):
            exigir(all(v in t for v in x), 'nivel de densidad inválido')
            x[:] = [t[v] for v in x]


# ------------------------------------------------- §12 PCM
def empacar(L, R, paso):
    r = [0] * (2 * len(L))
    r[0::2], r[1::2] = L, R
    if paso == 4:
        return struct.pack('<%dH' % len(r), *[v & 65535 for v in r])
    b = struct.pack('<%dI' % len(r), *[v & 0xffffff for v in r])
    s = bytearray(3 * len(r))
    for i in range(3):
        s[i::3] = b[i::4]
    return bytes(s)


def desempacar(b, paso):
    if paso == 4:
        v = list(struct.unpack('<%dh' % (len(b) // 2), b))
    else:
        s = bytearray(len(b) // 3 * 4)
        for i in range(3):
            s[i + 1::4] = b[i::3]
        v = [x >> 8 for x in struct.unpack('<%di' % (len(b) // 3), s)]
    return v[0::2], v[1::2]


# ------------------------------------------------- §13 Etiquetas
def leer_etiquetas(d):
    if d.i == len(d.b):
        anotar(['etiquetas.no'])
        return []
    anotar(['etiquetas.si'])
    exigir(len(d.b) - d.i >= 16, 'la entrada tiene datos sobrantes')
    inicio = d.i
    marca, version, largo = d.u32(), d.u32(), d.u32()
    exigir(marca == 0x4741544a, 'la entrada tiene datos sobrantes')
    exigir(version == 1, 'versión de etiquetas desconocida')
    exigir(largo <= 16 << 20 and len(d.b) - inicio == largo + 16, 'etiquetas incompletas')
    b = d.tomar(largo)
    exigir(d.u32() == zlib.crc32(d.b[inicio:inicio + 12 + largo]), 'etiquetas dañadas')
    r, i = [], 0
    while i < largo:
        exigir(largo - i >= 6, 'etiquetas mal formadas')
        k, v = struct.unpack('<HI', b[i:i + 6])
        i += 6
        clave = b[i:i + k]
        exigir(k and k + v <= largo - i and
               all(0x20 <= c <= 0x7d and c != 0x3d and not 0x61 <= c <= 0x7a for c in clave),
               'etiquetas mal formadas')
        r.append((clave.decode('ascii'), b[i + k:i + k + v]))
        i += k + v
    return r


# ------------------------------------------------- §2 y §3 Archivo completo
def leer_petal(b):
    """Devuelve (hz, paso, pares, PCM, etiquetas)."""
    d = Datos(b)
    cab = d.tomar(28)
    marca, version, hz, n, crc_pcm, indicador, largo = struct.unpack('<7I', cab)
    crc_cab = d.u32()
    exigir(marca == 0x41544550 and version == 0x44c, 'no es un PETAL v4')
    exigir(8000 <= hz <= 384000 and 1 <= n <= 715827876, 'descripción de audio inválida')
    paso = 4 if indicador & 4 else 6
    tipo = indicador & ~52
    exigir(largo <= 16 << 20, 'metadatos excesivos')
    meta = d.tomar(largo)
    exigir(crc_cab == zlib.crc32(meta, zlib.crc32(cab)), 'cabecera dañada')
    if indicador & 16 or indicador & 64:
        no_emitida('indicador %#x' % indicador)
    exigir(indicador & ~48 in (0, 1, 2, 3, 4, 6, 8, 12) and bool(largo) == bool(tipo), 'indicadores inválidos')
    repeticiones = bool(indicador & 32)
    anotar(['cab.%d_bits' % (4 * paso), 'cab.repeticiones_%s' % ('si' if repeticiones else 'no'),
            'cab.tipo_%d' % tipo])
    mapa = None
    if tipo:
        clase = {1: MapaCuartos, 2: Rejilla, 3: Alfabeto, 8: Densidad if paso == 4 else Afin}[tipo]
        mapa = clase(meta, n)
    L, R = [], []  # §10: la obra antes de restaurar las amplitudes
    pcm = []
    while len(L) < n:
        m = min(262144, n - len(L))
        pos = len(L)
        # §4.1
        largo = d.u32()
        refs = b''
        if repeticiones and largo >> 31:
            largo &= 0x7fffffff
            exigir(1 <= largo <= 53249, 'tabla de repeticiones de largo inválido')
            suma = d.u32()
            refs = d.tomar(largo)
            exigir(zlib.crc32(refs) == suma, 'tabla de repeticiones dañada')
            largo = d.u32()
        exigir(8 <= largo <= 6 * m + 4, 'tamaño de grupo inválido')
        suma = d.u32()
        carga = d.tomar(largo)
        exigir(zlib.crc32(carga) == suma, 'grupo dañado')
        a, b_ = leer_grupo(carga, m, paso)
        if refs:
            anotar(['rep.grupo'])
            sumar_repeticiones(refs, a, b_, L, R, paso)
        else:
            L += a
            R += b_
        x = [L[pos:], R[pos:]]
        if mapa:
            mapa.restaurar(x, pos)
        pcm.append(empacar(x[0], x[1], paso))
    if tipo == 2:
        mapa.terminar()
    pcm = b''.join(pcm)
    exigir(zlib.crc32(pcm) == crc_pcm, 'no coincide el CRC del PCM')
    return hz, paso, n, pcm, leer_etiquetas(d)


def cabecera_wav(hz, paso, n):
    """§12: WAV canónico de 44 bytes."""
    return struct.pack('<4sI4s4sIHHIIHH4sI', b'RIFF', 36 + paso * n, b'WAVE', b'fmt ', 16, 1, 2,
                       hz, paso * hz, paso, 4 * paso, b'data', paso * n)


PERFILES = ('minimo', 'normal', 'fuerte', 'compacto', 'compacto-fuerte')


def leer(b):
    """Elige el formato por la marca."""
    if b[:4] == b'UNI1':
        from lector_unidades import leer_unidades
        return leer_unidades(b)
    return leer_petal(b)


def verificar(junco, fuentes):
    total, mal = Counter(), 0
    for fuente in fuentes:
        for perfil in PERFILES:
            for etiquetar in (False, True):
                with tempfile.TemporaryDirectory() as t:
                    p, w = t + '/a.petal', t + '/a.wav'

                    def correr(*a):
                        subprocess.run([junco, *a], check=True, stdout=subprocess.DEVNULL)
                    correr(perfil, fuente, p)
                    if etiquetar:
                        correr('etiquetar', p, 'TITLE=Prueba ñandú', 'ARTIST=Nadie')
                    correr('leer', p, w)
                    BITACORA.clear()
                    try:
                        with open(p, 'rb') as f, open(w, 'rb') as g:
                            hz, paso, n, pcm, _ = leer(f.read())
                            igual = cabecera_wav(hz, paso, n) + pcm == g.read()
                        resultado = 'idéntico' if igual else 'DISTINTO'
                    except ErrorPetal as e:
                        igual, resultado = False, 'ERROR: %s' % e
                total += BITACORA
                mal += not igual
                print('%-8s %s %s%s' % (resultado, os.path.basename(fuente), perfil,
                                        ' con etiquetas' if etiquetar else ''), flush=True)
    for rama in sorted(total):
        print('  %-32s %d' % (rama, total[rama]))
    print('%d comparaciones, %d con problemas' % (2 * len(PERFILES) * len(fuentes), mal))
    return mal > 0


def main(argv):
    if len(argv) > 2 and argv[0] == '--verificar':
        return verificar(argv[1], argv[2:])
    opciones = {a for a in argv if a.startswith('--')}
    rutas = [a for a in argv if not a.startswith('--')]
    if len(rutas) != 2 or opciones - {'--bitacora', '--etiquetas'}:
        print(__doc__, file=sys.stderr)
        return 2
    try:
        with open(rutas[0], 'rb') as f:
            hz, paso, n, pcm, etiquetas = leer(f.read())
        with open(rutas[1], 'xb') as f:
            f.write(cabecera_wav(hz, paso, n) + pcm)
    except (ErrorPetal, OSError) as e:
        print('lector_referencia: %s' % e, file=sys.stderr)
        return 1
    if '--etiquetas' in opciones:
        for k, v in etiquetas:
            texto = '(%d bytes)' % len(v) if k == 'COVER' else v.decode('utf-8', 'replace')
            print('%s=%s' % (k, texto))
    if '--bitacora' in opciones:
        print(json.dumps(dict(sorted(BITACORA.items()))), file=sys.stderr)
    return 0


if __name__ == '__main__':
    sys.modules['lector_referencia'] = sys.modules['__main__']  # lector_unidades usa este mismo módulo
    sys.exit(main(sys.argv[1:]))

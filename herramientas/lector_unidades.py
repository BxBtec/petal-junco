"""Lector de referencia del formato por unidades, en Python puro.

Está escrito a partir de docs/FORMAT-UNITS.md, sin compartir código con el códec en C++.
Cada parte cita el apartado (§) que implementa. Lo usa lector_referencia.py.
"""
import os
import struct
import zlib

import lector_referencia as comun
from lector_referencia import anotar, con_signo, exigir, zigzag_inverso

MARCA = 0x31494e55
L0 = 1 << 31
Q = 21


# ------------------------------------------------- Anexo A
def _tablas():
    ruta = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'docs', 'UNIT-TABLES.txt')
    t = {}
    with open(ruta, encoding='utf-8') as f:
        for renglon in f:
            if renglon[0] == '#':
                continue
            nombre, valores = renglon.split(':')
            v = []
            for x in valores.split():
                a, _, veces = x.partition('x')
                v += [int(a)] * int(veces or 1)
            t[nombre] = v
    return t


def _inversa(frecuencias, total):
    """Por cada lugar: (símbolo, frecuencia, comienzo)."""
    r, c = [], 0
    for s, f in enumerate(frecuencias):
        r += [(s, f, c)] * f
        c += f
    assert c == total
    return r


_T = _tablas()
LARGO, DELTA = _inversa(_T['LARGO'], 2048), _inversa(_T['DELTA'], 2048)
ORDEN = _inversa(_T['ORDEN'], 4096)
INDICE = [_inversa(_T['Q%d' % k], 4096) for k in range(48)]
PAREJAS = [_inversa(_T['P%d' % k], 4096) for k in range(32)]
PARTIR = [_inversa([p, 4096 - p], 4096) for p in (1600, 2048, 2048)]


# ------------------------------------------------- §4 Estados y palabras
class Flujo:
    def __init__(self, b, i, cuantos):
        self.b, self.i = b, i
        exigir(len(b) - i >= 8 * cuantos, 'unidad incompleta')
        self.e = list(struct.unpack_from('<%dQ' % cuantos, b, i))
        self.i += 8 * cuantos

    def palabra(self):
        exigir(self.i + 4 <= len(self.b), 'unidad incompleta')
        self.i += 4
        return struct.unpack_from('<I', self.b, self.i - 4)[0]

    def sacar(self, j, tabla, p):
        x = self.e[j]
        lugar = x & ((1 << p) - 1)
        s, f, c = tabla[lugar]
        x = (x >> p) * f + lugar - c
        self.e[j] = x if x >= L0 else x << 32 | self.palabra()
        return s


class Sueltos:
    """§7: 31 bits de cada estado final y después las palabras restantes."""

    def __init__(self, f):
        exigir(all(x >> 31 == 1 for x in f.e), 'estado final inválido')
        self.n = 31 * len(f.e) + 8 * (len(f.b) - f.i)
        self.v = int.from_bytes(f.b[f.i:], 'little') << 31 * len(f.e)
        for j, x in enumerate(f.e):
            self.v |= (x & (L0 - 1)) << 31 * j

    def tomar(self, k):
        exigir(k <= self.n, 'faltan bits')
        r = self.v & ((1 << k) - 1)
        self.v >>= k
        self.n -= k
        return r


# ------------------------------------------------- §5 Árbol
def leer_hojas(f, largo, nivel=0):
    if largo > 512 and nivel < 3 and f.sacar(0, PARTIR[nivel], 12) == 0:
        anotar(['uni.partir_%d' % nivel])
        return leer_hojas(f, largo // 2, nivel + 1) + leer_hojas(f, largo // 2, nivel + 1)
    orden = f.sacar(0, ORDEN, 12)
    exigir(orden <= largo, 'orden inválido')
    return [(largo, [f.sacar(0, INDICE[k], 12) - 42 for k in range(orden)])]


# ------------------------------------------------- §6 Errores
def leer_errores(f, total):
    r, escala = [], None
    while len(r) < total:
        if escala is None:
            x = f.e[0]
            escala = x >> 4 & 255
            x = (x >> 12) * 16 + (x & 15)
            f.e[0] = x if x >= L0 else x << 32 | f.palabra()
        else:
            escala = (escala + f.sacar(0, DELTA, 11)) & 255
        largo = 16 << f.sacar(0, LARGO, 11)
        exigir(largo <= total - len(r), 'tramo inválido')
        if escala == 126:
            anotar(['uni.tramo_en_cero'])
            r += [0] * largo
            continue
        s = escala & 127
        exigir(s <= 100, 'escala inválida')
        fila = 16 * (escala >> 7) + (s if s < 12 else 12 + (s & 3))
        k = (0 if s < 8 else (s - 8) >> 2) - _T['ESTRECHAR'][fila]
        anotar(['uni.tramo_%s' % ('bits_aparte' if k >= 10 else 'comun')])
        mascara, tabla = (1 << k) - 1, PAREJAS[fila]
        for a in range(0, largo, 128):
            q = min(128, largo - a)
            if k >= 10:
                exigir(f.i + q * k // 8 <= len(f.b), 'unidad incompleta')
                bajos = int.from_bytes(f.b[f.i:f.i + q * k // 8], 'little')
                f.i += q * k // 8
            for i in range(0, q, 2):
                j = i // 2 % len(f.e)
                if k < 10:
                    b = f.e[j]
                    f.e[j] >>= 2 * k
                else:
                    b = bajos >> i * k
                w = f.sacar(j, tabla, 12)
                u, v = w & 15, w >> 4
                if w == 255:
                    anotar(['uni.escape'])
                    z = f.palabra()
                    u, v = z & 65535, z >> 16
                for alto, bajo in ((u, b & mascara), (v, b >> k & mascara)):
                    r.append(zigzag_inverso((alto << k | bajo) & 0xffffffff))
    return r


# ------------------------------------------------- §8 Reflexiones a coeficientes
def subir(a, c):
    k = len(a)
    r = [a[i] - ((c * a[k - 1 - i] + (1 << (Q - 1))) >> Q) for i in range(k)]
    exigir(all(-L0 <= x < L0 for x in r), 'predictor inválido')
    return r + [c]


def reflexion(q):
    return -_T['REFLEXION'][-q] if q < 0 else _T['REFLEXION'][q]


BINOMIO = {1: (1,), 2: (2, -1), 3: (3, -3, 1), 4: (4, -6, 4, -1)}


# ------------------------------------------------- §3 Una unidad
def leer_unidad(b, numero, N, bits):
    """Devuelve (PCM, pares)."""
    paso = bits // 4
    h0, h1, suma = struct.unpack_from('<3I', b)
    exigir(h1 & 0xffffff == numero, 'unidad fuera de lugar')
    exigir(zlib.crc32(b[12:], zlib.crc32(b[:8])) == suma, 'unidad dañada')
    modo, i, n = h1 >> 24, 12, N
    if modo & 1:
        exigir(len(b) >= 16, 'unidad incompleta')
        n, i = struct.unpack_from('<I', b, 12)[0], 16
        exigir(1 <= n <= N, 'largo inválido')
    if modo & 4:
        anotar(['uni.constante' if modo & 2 else 'uni.silencio'])
        exigir(not modo & 2 or len(b) - i >= paso, 'unidad incompleta')
        return (b[i:i + paso] if modo & 2 else bytes(paso)) * n, n
    if modo & 2:
        anotar(['uni.literal'])
        exigir(len(b) - i >= n * paso, 'unidad incompleta')
        return b[i:i + n * paso], n
    f = Flujo(b, i, 1 if modo & 128 else 4)
    anotar(['uni.estados_%d' % len(f.e), 'uni.estereo_%d' % (modo >> 4 & 3)])
    nn = (n + 127) // 128 * 128
    hojas = [leer_hojas(f, nn), leer_hojas(f, nn)]
    r = leer_errores(f, 2 * nn)
    x = [r[:nn], r[nn:]]
    # §7
    s = Sueltos(f)
    canal = []
    for c in range(2):
        des = s.tomar(5) if s.tomar(1) else 0
        qc = s.tomar(4)
        fijo = 1 + s.tomar(2) if s.tomar(1) else 0
        exigir(not fijo or len(hojas[c]) == 1 and not hojas[c][0][1] and nn > 8, 'predictor fijo inválido')
        canal.append((des, qc, fijo))
    puntas = (0, 1, 3, 5, 7, 9, 13, 17)[s.tomar(3)]
    cruce, corre = [], 0
    if puntas:
        corre = s.tomar(4)
        for _ in range(puntas):
            g = 0
            while not s.tomar(1):
                g += 1
                exigir(g < 20, 'coeficiente inválido')
            cruce.append(zigzag_inverso((1 << g) + s.tomar(g) - 1))
    # §8.1
    if puntas:
        anotar(['uni.cruce_%d%s' % (puntas, '_reves' if modo & 8 else '')])
        a, o = (x[1], x[0]) if modo & 8 else (x[0], x[1])
        frio = max(len(hojas[0][0][1]), len(hojas[1][0][1]), canal[0][2], canal[1][2])
        m = puntas // 2
        ancho = [0] * m + a + [0] * m
        for t in range(frio, nn):
            v = (1 << corre >> 1) + sum(cruce[j] * ancho[t + j] for j in range(puntas))
            if modo & 64:
                v = con_signo(v, 32)
            o[t] = con_signo(o[t] + (v >> corre), 32)
    # §8.2 a §8.4
    for c in range(2):
        des, qc, fijo = canal[c]
        y = x[c]
        if fijo:
            anotar(['uni.fijo_%d' % fijo])
            for t in range(fijo):
                y[t] = con_signo(s.tomar(25), 25)
            for t in range(fijo, nn):
                y[t] = con_signo(y[t] + sum(p * y[t - 1 - j] for j, p in enumerate(BINOMIO[fijo])), 32)
        else:
            o = 0
            for g, (largo, indices) in enumerate(hojas[c]):
                a, d = [], 0
                if not g:
                    d, extra, acumulada = len(indices), [0] * len(indices), 0
                    for k in reversed(range(d)):
                        acumulada += _T['GANANCIA'][abs(indices[k])]
                        extra[k] = min(24, (acumulada + 128) >> 8)
                    for t in range(d):
                        v = (y[t] << extra[t]) + s.tomar(extra[t])
                        z = (1 << (Q - 1)) + sum(p * y[t - 1 - j] for j, p in enumerate(a))
                        y[t] = con_signo(v + (z >> Q), 32)
                        a = subir(a, reflexion(indices[t]))
                else:
                    for q in indices:
                        a = subir(a, reflexion(q))
                if a:
                    anotar(['uni.filtro_%s' % ('32_bits' if qc else '64_bits')])
                    p = qc or Q
                    if qc:
                        a = [(v + (1 << (Q - qc - 1))) >> (Q - qc) for v in a]
                    for t in range(o + d, o + largo):
                        z = (1 << (p - 1)) + sum(v * y[t - 1 - j] for j, v in enumerate(a))
                        if qc:
                            z = con_signo(z, 32)
                        y[t] = con_signo(y[t] + (z >> p), 32)
                o += largo
        if des:
            anotar(['uni.bits_comunes'])
            x[c] = [con_signo(v << des, 32) for v in y]
    # §9
    u, v = x[0][:n], x[1][:n]
    base = modo >> 4 & 3
    if base == 1:
        d = [p - (q >> 1) for p, q in zip(u, v)]
        u, v = [p + q for p, q in zip(d, v)], d
    elif base == 2:
        v = [p - q for p, q in zip(u, v)]
    elif base == 3:
        u = [p + q for p, q in zip(u, v)]
    return comun.empacar(u, v, paso), n


# ------------------------------------------------- §2 Archivo completo
def leer_unidades(b):
    """Devuelve (hz, paso, pares, PCM, etiquetas), como leer_petal."""
    exigir(len(b) >= 20, 'entrada incompleta')
    marca, hz, pares, N, bits, version, suma = struct.unpack_from('<3IH2BI', b)
    exigir(marca == MARCA and suma == zlib.crc32(b[:16]), 'cabecera dañada')
    exigir(version == 1 and N == 2048, 'versión desconocida')
    exigir(bits in (16, 24) and 8000 <= hz <= 384000 and 1 <= pares <= 715827876, 'descripción de audio inválida')
    pcm, i = [], 20
    for u in range((pares + N - 1) // N):
        exigir(len(b) - i >= 12, 'entrada incompleta')
        h = struct.unpack_from('<I', b, i)[0]
        largo = 4 * (h >> 16)
        exigir(h & 65535 == 0x754a and 12 <= largo <= len(b) - i, 'unidad inválida')
        p, n = leer_unidad(b[i:i + largo], u, N, bits)
        exigir(n == min(N, pares - u * N), 'largo de unidad inválido')
        pcm.append(p)
        i += largo
    d = comun.Datos(b)
    d.i = i
    return hz, bits // 4, pares, b''.join(pcm), comun.leer_etiquetas(d)

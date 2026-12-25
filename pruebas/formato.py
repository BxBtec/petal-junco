#!/usr/bin/env python3
"""Compara el lector de referencia con `junco leer`, byte por byte.

Uso: formato.py RAIZ_DE_JUNCO CARPETA_TEMPORAL [CARPETA_CON_FLAC_REALES] [filtro]
Sin carpeta de música corre sólo las señales sintéticas. Necesita ffmpeg para la música.
Escribe CARPETA_TEMPORAL/bitacora.json con las ramas del formato ejercidas por cada archivo.
"""
import json, math, os, random, struct, subprocess, sys, filecmp
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
raiz, tmp = map(os.path.abspath, sys.argv[1:3])
musica = os.path.abspath(sys.argv[3]) if len(sys.argv) > 3 and sys.argv[3] != '-' else None
filtro = sys.argv[4] if len(sys.argv) > 4 else ''
JUNCO, LECTOR = raiz + '/construido/junco', raiz + '/herramientas/lector_referencia.py'
os.makedirs(tmp, exist_ok=True)

def wav(ruta, hz, bits, pares):
    b = bits // 8
    v = [x for p in pares for x in p]
    if bits == 16: d = struct.pack('<%dh' % len(v), *v)
    else:
        e = struct.pack('<%di' % len(v), *v); d = bytearray(3 * len(v))
        for i in range(3): d[i::3] = e[i::4]
    with open(ruta, 'wb') as f:
        f.write(struct.pack('<4sI4s4sIHHIIHH4sI', b'RIFF', 36 + len(d), b'WAVE', b'fmt ', 16, 1, 2, hz, hz * 2 * b, 2 * b, bits, b'data', len(d)) + d)

def leer(ruta):
    b = open(ruta, 'rb').read(); i = 12
    while b[i:i + 4] != b'data':
        if b[i:i + 4] == b'fmt ': bits = struct.unpack('<H', b[i + 22:i + 24])[0]; hz = struct.unpack('<I', b[i + 12:i + 16])[0]
        i += 8 + struct.unpack('<I', b[i + 4:i + 8])[0]
    d = b[i + 8:i + 8 + struct.unpack('<I', b[i + 4:i + 8])[0]]
    if bits == 16: v = struct.unpack('<%dh' % (len(d) // 2), d)
    else:
        e = bytearray(len(d) // 3 * 4)
        for k in range(3): e[k + 1::4] = d[k::3]
        v = [x >> 8 for x in struct.unpack('<%di' % (len(d) // 3), e)]
    return hz, bits, list(zip(v[0::2], v[1::2]))

def cancion(n, hz, amp, semilla, ruido=.02):
    """Acordes con ataque, caída y algo de ruido."""
    r = random.Random(semilla); y = []; notas = []
    for i in range(n):
        if i % (hz // 3) == 0:
            notas = [(r.choice([110, 131, 165, 196, 220, 262, 330, 392, 440]) * r.choice([1, 2]) * 2 * math.pi / hz, r.random(), r.random()) for _ in range(4)]; t0 = i
        env = math.exp(-(i - t0) / hz * 4)
        a = b = 0
        for w, p, q in notas:
            s = math.sin(w * i) + .3 * math.sin(2 * w * i); a += s * p; b += s * q
        g = r.gauss(0, ruido); h = r.gauss(0, ruido)
        y.append((amp * (a * env / 5 + g), amp * (b * env / 5 + h)))
    return y

def ent(y, tope): return [tuple(max(-tope - 1, min(tope, round(v))) for v in p) for p in y]
f32 = lambda x: struct.unpack('<f', struct.pack('<f', x))[0]
S = {}
def senal(f): S[f.__name__] = f; return f
@senal
def silencio16(): return 44100, 16, [(0, 0)] * 100000
@senal
def silencio24(): return 48000, 24, [(0, 0)] * 300000
def corto(n, bits):
    r = random.Random(n); m = 900 << (bits - 16)
    return 44100, bits, [(round(m * math.sin(i / 9)) + r.randrange(-3, 4), round(m * math.sin(i / 9 + 1))) for i in range(n)]
for n in (1, 2, 7, 8, 9, 63, 64, 65, 127, 128, 129, 511, 512, 513, 700, 1025, 3000, 4095, 4096, 4097, 5000, 8191, 8192, 8193, 12289, 20001):
    for bits in (16, 24): S['corto_%d_%d' % (bits, n)] = lambda n=n, bits=bits: corto(n, bits)
@senal
def ruido16():
    r = random.Random(1); return 44100, 16, [(r.randrange(-32768, 32768), r.randrange(-32768, 32768)) for _ in range(90000)]
@senal
def ruido24():
    r = random.Random(2); return 96000, 24, [(r.randrange(-1 << 23, 1 << 23), r.randrange(-1 << 23, 1 << 23)) for _ in range(90000)]
@senal
def rafagas24():  # ruido a pleno sobre silencio: fuerza literales y saltos de escala
    r = random.Random(3); y = []
    for i in range(280000):
        m = [0, 3, 1 << 23, 200, 1 << 15, 40000 * 8][i // 700 % 6]
        y.append((r.randrange(-m, m), r.randrange(-m, m)) if m else (0, 0))
    return 96000, 24, y
@senal
def clics16():
    r = random.Random(4); return 44100, 16, [((32767 if r.random() < .5 else -32768), 5) if r.random() < .0004 else (r.randrange(-1, 2), r.randrange(-1, 2)) for i in range(120000)]
@senal
def seno16(): return 44100, 16, [(round(12000 * math.sin(i * .031)), round(12000 * math.sin(i * .031))) for i in range(100000)]
@senal
def opuestos24(): return 44100, 24, [(round(4e6 * math.sin(i * .031)), -round(4e6 * math.sin(i * .031))) for i in range(100000)]
@senal
def cancion16(): return 44100, 16, ent(cancion(44100 * 7, 44100, 14000, 5), 32767)
@senal
def cancion24(): return 48000, 24, ent(cancion(48000 * 7, 48000, 3e6, 6), 8388607)
@senal
def relleno_16_en_24(): return 44100, 24, [(a * 256, b * 256) for a, b in ent(cancion(44100 * 5, 44100, 14000, 7), 32767)]
@senal
def bucle16():
    y = ent(cancion(44100 * 2, 44100, 14000, 8, .1), 32767); return 44100, 16, y * 6
@senal
def bucle24():
    y = ent(cancion(48000 * 2, 48000, 3e6, 9, .1), 8388607); return 48000, 24, y * 5
@senal
def bucle_volumen16():
    y = cancion(44100 * 2, 44100, 14000, 10, .1); return 44100, 16, ent([(a * g, b * g) for g in (1, .7, -.9, .5, 1.1, .8) for a, b in y], 32767)
@senal
def bucle_volumen24():
    y = cancion(48000 * 2, 48000, 2e6, 11, .1); return 48000, 24, ent([(a * g, b * g) for g in (1, .7, .9, .5, 1.1) for a, b in y], 8388607)
@senal
def rejilla16():
    return 44100, 16, [tuple(round(f32(f32(1.9) * v)) for v in p) for p in ent(cancion(44100 * 8, 44100, 7000, 12), 16000)]
@senal
def rejilla24_dos_pasos():
    g, h = f32(3.3), f32(1.37)
    return 44100, 24, [tuple(round(f32(round(f32(v * g)) * h)) for v in p) for p in ent(cancion(44100 * 8, 44100, 30000, 13), 1 << 20)]
@senal
def rejilla24_piso():
    g = f32(2.7); r = random.Random(14)
    return 96000, 24, [tuple(math.floor(f32(v * g)) + (r.random() < .004) * r.choice([1, -1, 9]) for v in p) for p in ent(cancion(96000 * 6, 96000, 20000, 14), 1 << 20)]
@senal
def rejilla24_con_tramos_libres():
    g = f32(2.7); r = random.Random(15)
    y = ent(cancion(44100 * 8, 44100, 20000, 15), 1 << 20)
    return 44100, 24, [tuple(round(f32(v * g)) + (i // 40000 % 3 == 2) * r.randrange(3) for v in p) for i, p in enumerate(y)]
def ralo(hz, bits, y, k, semilla, uno=False):
    r = random.Random(semilla); t = [{}, {}]
    def f(c, v):
        if uno and c: return v
        if v not in t[c]: t[c][v] = k * v + r.randrange(k)
        return t[c][v]
    return hz, bits, [(f(0, a), f(1, b)) for a, b in y]
@senal
def densidad16(): return ralo(44100, 16, ent(cancion(44100 * 8, 44100, 5000, 16), 8000), 3, 16)
@senal
def bucle_densidad16():
    h, b, y = ralo(44100, 16, ent(cancion(88200, 44100, 5000, 27, .1), 8000), 3, 27); return h, b, y * 5
@senal
def bucle_rejilla24():
    y = [tuple(round(f32(v * f32(2.7))) for v in p) for p in ent(cancion(88200, 44100, 300000, 28, .1), 1 << 21)]; return 44100, 24, y * 5
@senal
def densidad16_un_canal(): return ralo(44100, 16, ent(cancion(44100 * 8, 44100, 5000, 17), 8000), 3, 17, True)
@senal
def alfabeto24(): return ralo(44100, 24, ent(cancion(1070000, 44100, 9000, 18), 32767), 9, 18)
@senal
def alfabeto24_un_canal(): return ralo(48000, 24, ent(cancion(1070000, 48000, 9000, 19), 32767), 9, 19, True)
@senal
def cuartos24():  # niveles ralos y, uno de cada cuatro bloques, ruido lejos de cero con niveles que no se repiten
    r = random.Random(20); _, _, y = ralo(44100, 24, ent(cancion(1100000, 44100, 3000, 20), 32767), 9, 20)
    f = lambda: 3000000 + r.randrange(*r.choice(((-20000, 20000), (-4000000, 4000000))))
    return 44100, 24, [(f(), f()) if i // 4096 % 4 == 3 else p for i, p in enumerate(y)]
@senal
def rejilla16_niveles_muy_separados():
    return 44100, 16, [tuple(20 * v for v in p) for p in ent(cancion(44100 * 8, 44100, 700, 23), 1600)]
@senal
def promedio_de_dos24():  # la tercera parte es el promedio exacto de las dos primeras
    n = 60000; r = random.Random(24)
    a, b = ([(r.gauss(0, 4e5), r.gauss(0, 4e5)) for _ in range(n)] for _ in range(2))
    return 44100, 24, ent(a + b + [((x + u) / 2, (y + v) / 2) for (x, y), (u, v) in zip(a, b)], 8388607)
def filtrado(n, semilla):  # la diferencia es el centro pasado por un filtro de 25 puntas
    r = random.Random(semilla); q = [r.choice((-1, 1)) * r.randrange(30, 61) / 256 for _ in range(25)]
    m = [round(r.gauss(0, 2e5)) for _ in range(n + 24)]
    y = []
    for i in range(n):
        d = round(sum(c * m[i + j] for j, c in enumerate(q))); b = m[i + 12] - (d >> 1); y.append((b + d, b))
    return 44100, 24, ent(y, 8388607)
@senal
def filtro25_corto(): return filtrado(8100, 25)
@senal
def filtro25_largo(): return filtrado(100000, 26)
def impulsos(bits, cada, semilla):
    r = random.Random(semilla); return 44100, bits, [tuple(r.choice((-1, 1)) if r.random() * cada < 1 else 0 for _ in range(2)) for _ in range(60000)]
for c in (4, 10, 30, 100, 300, 1000, 5000):
    S['impulsos16_%d' % c] = lambda c=c: impulsos(16, c, c)
    S['impulsos24_%d' % c] = lambda c=c: impulsos(24, c, c)
def afin(n, g, h, k, f0, f1, periodo, semilla, suelto=0):
    g, h, k = map(f32, (g, h, k)); r = random.Random(semilla)
    def s(u, p):
        if periodo > 1 and u % 5 in (2, 4) and r.random() > .002: u += 1
        return math.trunc(f32(math.trunc(f32(math.trunc(f32((u + p) * g)) * h)) * k)) + (r.random() < suelto)
    y = ent(cancion(n, 44100, 150000, semilla), 1 << 21)
    return 44100, 24, [(s(a, f0), s(b, f1)) for a, b in y]
@senal
def afin24(): return afin(400000, 2.6, .83, 1.29, .25, -.125, 1, 21)
@senal
def afin24_mascara(): return afin(400000, 2.6, .83, 1.29, .25, -.125, 2, 22, .001)
del S['corto_16_1'], S['corto_24_1']
S['un_par16'] = lambda: (44100, 16, [(-32768, 32767)])
S['un_par24'] = lambda: (384000, 24, [(-8388608, 8388607)])
S['un_par_cero'] = lambda: (8000, 16, [(0, 0)])

def correr(a): return subprocess.run(a, capture_output=True, text=True)
def caso(nombre, origen, perfil, etiquetas):
    base = '%s/%s_%s%s' % (tmp, nombre, perfil, '_etiq' if etiquetas else '')
    p, w1, w2 = base + '.petal', base + '.cpp.wav', base + '.py.wav'
    for f in (p, w1, w2):
        if os.path.exists(f): os.remove(f)
    r = correr([JUNCO, perfil, origen, p])
    if r.returncode: return base, 'no se pudo comprimir: ' + r.stderr, {}
    if etiquetas:
        r = correr([JUNCO, 'etiquetar', p, 'TITLE=Prueba ñandú', 'ARTIST=Nadie', 'COVER=@' + LECTOR])
        if r.returncode: return base, r.stderr, {}
    r = correr([JUNCO, 'leer', p, w1])
    if r.returncode: return base, 'junco leer: ' + r.stderr, {}
    r = correr([sys.executable, LECTOR, '--bitacora', p, w2])
    if r.returncode: return base, 'python: ' + r.stderr[-600:], {}
    ok = filecmp.cmp(w1, w2, False)
    for f in (w1, w2): os.remove(f)
    return base, None if ok else 'DIFIEREN', json.loads(r.stderr)

def preparar_sintetica(n):
    o = '%s/%s.wav' % (tmp, n)
    if not os.path.exists(o): wav(o, *S[n]())
    return n, o
def preparar_real(a):
    f, ini, dur, hz = a; n = 'real_%s_%d%s' % (f[4:-5], ini, '_%d' % hz if hz else ''); o = '%s/%s.wav' % (tmp, n)
    bits = f[4:6]
    r = correr(['ffmpeg', '-v', 'error', '-y', '-ss', str(ini), '-t', str(dur), '-i', musica + '/' + f, '-ac', '2'] + (['-ar', str(hz)] if hz else []) +
           ['-bitexact', '-c:a', 'pcm_s%sle' % bits, o])
    assert not r.returncode, r.stderr
    return n, o

if __name__ == '__main__':
    from multiprocessing import Pool
    with Pool() as pool: fuentes = pool.map(preparar_sintetica, [n for n in S if filtro in n], 1)
    if musica:
        pedidos = []
        for j, f in enumerate(sorted(os.listdir(musica))):
            if f.endswith('.flac'):
                pedidos += [(f, 40, 7, 0), (f, 60, 4, [48000, 96000, 44100, 192000][j % 4])]
                if 'electronica' in f or 'hiphop' in f or 'pop' in f: pedidos.append((f, 55, 18, 0))
        with ThreadPoolExecutor() as ex: fuentes += [x for x in ex.map(preparar_real, pedidos) if filtro in x[0]]
    trabajos = [(n, o, p, e) for i, (n, o) in enumerate(fuentes) for p in ('minimo', 'normal', 'fuerte', 'compacto', 'compacto-fuerte') for e in ([False, True] if i % 8 == 0 else [False])]
    total, donde, res, mal = Counter(), {}, {}, 0
    with ThreadPoolExecutor(os.cpu_count()) as ex:
        for base, error, b in ex.map(lambda t: caso(*t), trabajos):
            n = os.path.basename(base); res[n] = b
            if error: mal += 1; print('MAL', n, error)
            total.update(b)
            for k in b: donde.setdefault(k, []).append(n)
    json.dump({'casos': res, 'ramas': {k: {'veces': total[k], 'archivos': len(donde[k]), 'ejemplos': donde[k][:3]} for k in sorted(total)}}, open(tmp + '/bitacora.json', 'w'), indent=1)
    for k in sorted(total): print('%-32s %9d veces, %4d archivos, p. ej. %s' % (k, total[k], len(donde[k]), donde[k][0]))
    print('%d casos, %d con problemas' % (len(trabajos), mal))
    sys.exit(mal > 0)

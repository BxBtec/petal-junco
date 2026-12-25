#!/usr/bin/env python3
"""Rehace los gráficos y las tablas de Junco a partir de datos/.

    python3 herramientas/graficos.py            escribe docs/graficos/*.svg
    python3 herramientas/graficos.py tablas     imprime en Markdown las tablas de docs/MEDICIONES.md

Solo usa la biblioteca estándar. Antes de dibujar recalcula la frontera desde los bytes y los
tiempos de cada obra, y se detiene si no coincide con datos/frontera.csv.
"""
import csv
import math
import statistics
import sys
from html import escape
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
DATOS = RAIZ / 'datos'
SALIDA = RAIZ / 'docs' / 'graficos'
# Un par es una muestra del canal izquierdo y otra del derecho. A 44,1 kHz, una hora
# tiene 158,76 millones de pares: así se pasa de nanosegundos por par a segundos por hora.
SEGUNDOS_POR_HORA = 44100 * 3600 / 1e9

TEMAS = {
    'claro': dict(fondo='#FFFFFF', tinta='#1B1C1E', texto='#55595E', grilla='#E4E6E8',
                  ajeno='#868B91', propio='#F2C230', barra='#D9A514', aro='#1B1C1E', linea='#1B1C1E'),
    'oscuro': dict(fondo='#0D1117', tinta='#ECEEF0', texto='#A6ACB3', grilla='#262C34',
                   ajeno='#7A818A', propio='#F2C230', barra='#F2C230', aro='#0D1117', linea='#F2C230'),
}
LETRA = "-apple-system,BlinkMacSystemFont,'Segoe UI',Helvetica,Arial,sans-serif"


def leer(nombre):
    with open(DATOS / nombre, encoding='utf-8', newline='') as h:
        return list(csv.DictReader(h))


def num(v, decimales=1):
    return f'{v:,.{decimales}f}'.replace(',', ' ').replace('.', ',').replace(' ', '.')


# ---------------------------------------------------------------- cuentas

def cargar():
    obras = leer('bytes_por_obra.csv')
    compresores = {r['codec']: r for r in leer('compresores.csv')}
    tiempos = {}
    for r in leer('tiempos_por_obra.csv'):
        rondas = [int(r[f'cpu_ns_{i}']) for i in range(1, 8) if r[f'cpu_ns_{i}']]
        tiempos[r['que'], r['codec'], r['obra']] = rondas
    return obras, compresores, tiempos


def frontera(obras, compresores, tiempos):
    """Tamaño (% del WAV) y tiempo (ns por par). El tiempo es la mediana de los totales de cada ronda."""
    wav = sum(int(o['wav']) for o in obras)
    pares = sum(int(o['pares']) for o in obras)
    r = {}
    for c in compresores:
        fila = {'tam': 100 * sum(int(o[c]) for o in obras) / wav}
        for que in ('escribir', 'leer'):
            rondas = zip(*(tiempos[que, c, o['obra']] for o in obras))
            fila[que] = statistics.median(sum(x) for x in rondas) / pares
        r[c] = fila
    for que in ('escribir', 'leer'):
        for c, f in r.items():
            f['en_' + que] = not any(
                g['tam'] <= f['tam'] and g[que] <= f[que] and (g['tam'] < f['tam'] or g[que] < f[que])
                for d, g in r.items() if d != c)
    return r


def comprobar(todas):
    for r in leer('frontera.csv'):
        f = todas[r['codec']]
        for clave, valor, margen in (('porcentaje_wav', f['tam'], 1e-4), ('escribir_ns', f['escribir'], .006),
                                     ('leer_ns', f['leer'], .006)):
            if abs(float(r[clave]) - valor) > margen:
                raise SystemExit(f"frontera.csv no coincide: {r['codec']} {clave} {r[clave]} y {valor}")
        for que in ('escribir', 'leer'):
            if int(r['frontera_' + que]) != f['en_' + que]:
                raise SystemExit(f"frontera.csv no coincide: {r['codec']} en la frontera al {que}")


# ---------------------------------------------------------------- dibujo

class Lienzo:
    def __init__(self, tema, ancho, alto, titulo, descripcion):
        self.t, self.ancho, self.alto = TEMAS[tema], ancho, alto
        self.p = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {ancho} {alto}" width="{ancho}" '
                  f'height="{alto}" role="img" font-family="{LETRA}">',
                  f'<title>{escape(titulo)}</title><desc>{escape(descripcion)}</desc>',
                  f'<rect width="{ancho}" height="{alto}" rx="6" fill="{self.t["fondo"]}"/>']

    def texto(self, x, y, s, tam=12, tono='texto', peso=400, ancla='start', extra=''):
        self.p.append(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{tam}" font-weight="{peso}" '
                      f'text-anchor="{ancla}" fill="{self.t[tono]}" stroke="{self.t["fondo"]}" stroke-width="3" '
                      f'stroke-linejoin="round" paint-order="stroke" {extra}>{escape(s)}</text>')

    def linea(self, x1, y1, x2, y2, tono='grilla', grosor=1, extra=''):
        self.p.append(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" '
                      f'stroke="{self.t[tono]}" stroke-width="{grosor}" {extra}/>')

    def trazo(self, puntos, tono='linea', grosor=2, extra=''):
        d = 'M' + 'L'.join(f'{x:.1f} {y:.1f}' for x, y in puntos)
        self.p.append(f'<path d="{d}" fill="none" stroke="{self.t[tono]}" stroke-width="{grosor}" '
                      f'stroke-linejoin="round" stroke-linecap="round" {extra}/>')

    def ajeno(self, x, y, nombre=''):
        self.p.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="4.5" fill="{self.t["ajeno"]}" '
                      f'stroke="{self.t["fondo"]}" stroke-width="1.5"><title>{escape(nombre)}</title></circle>')

    def propio(self, x, y, nombre='', r=6):
        self.p.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{r}" fill="{self.t["propio"]}" '
                      f'stroke="{self.t["aro"]}" stroke-width="2"><title>{escape(nombre)}</title></circle>')

    def guardar(self, nombre):
        (SALIDA / nombre).write_text('\n'.join(self.p) + '\n</svg>\n', encoding='utf-8')


# Dónde va cada nombre: corrimiento desde el punto y ancla. Lo que no figura queda sin nombre
# en el gráfico y se lee en la tabla de docs/MEDICIONES.md.
ROTULOS = {
    'escribir': {
        'junco': (-12, 4, 'end'), 'normal': (-10, 20, 'end'), 'fuerte': (8, 24, 'start'), 'arco1': (0, 24, 'middle'),
        'flac8': (9, 4, 'start'), 'flac5': (9, 4, 'start'), 'ttar': (9, 4, 'start'), 'ofr10': (0, -11, 'middle'),
        'ofr2': (0, -11, 'middle'), 'takx2': (0, 19, 'middle'), 'alac': (-9, 4, 'end'), 'wavpack': (9, 4, 'start'),
        'ape4000': (9, 4, 'start'), 'tola_fast': (0, -11, 'middle'), 'srla6': (9, 4, 'start'), 'takx0': (9, 4, 'start'),
        'wavpack_hhx6': (-9, 0, 'end'), 'dana0': (9, 4, 'start'),
    },
    'leer': {
        'junco': (-46, -8, 'end'), 'normal': (-46, 5, 'end'), 'fuerte': (-46, 18, 'end'), 'arco1': (0, 24, 'middle'),
        'flac8': (9, 4, 'start'), 'flac5': (9, 4, 'start'), 'ttar': (-9, 4, 'end'), 'ofr10': (0, -11, 'middle'),
        'ofr2': (9, 4, 'start'), 'takx2': (0, 19, 'middle'), 'alac': (9, 4, 'start'), 'wavpack': (9, 4, 'start'),
        'ape4000': (9, 4, 'start'), 'takx0': (9, 4, 'start'), 'tak0': (0, 19, 'middle'), 'dana0': (9, 4, 'start'),
        'als_z3': (0, -11, 'middle'), 'flaco8': (-9, 4, 'end'),
    },
}


def nube(tema, que, datos, compresores):
    verbo = {'escribir': 'comprimir', 'leer': 'leer'}[que]
    A, H = 860, 560
    izq, der, arr, aba = 62, 24, 84, 58
    x0, x1 = {'escribir': (.9, 1100), 'leer': (.32, 260)}[que]
    y0, y1 = 50.6, 62.5
    X = lambda ns: izq + (A - izq - der) * math.log(ns * SEGUNDOS_POR_HORA / x0) / math.log(x1 / x0)
    Y = lambda p: H - aba - (H - arr - aba) * (p - y0) / (y1 - y0)
    s = Lienzo(tema, A, H, f'Tamaño contra tiempo al {verbo}',
               'Nube de 33 compresores. Los cuatro propios forman el borde de abajo a la izquierda.')
    s.texto(20, 30, f'Los 33 compresores al {verbo}: tamaño contra tiempo', 17, 'tinta', 600)
    s.texto(20, 51, 'Tamaño del archivo, en % del WAV. Más abajo es más chico; más a la izquierda, más rápido.', 12.5)
    for p in range(52, 63, 2):
        s.linea(izq, Y(p), A - der, Y(p))
        s.texto(izq - 9, Y(p) + 4, f'{p} %', 12, ancla='end')
    s.linea(izq, H - aba, A - der, H - aba, 'ajeno')
    for v in (.5, 1, 3, 10, 30, 100, 300, 1000):
        if x0 <= v <= x1:
            x = X(v / SEGUNDOS_POR_HORA)
            s.linea(x, H - aba, x, H - aba + 5, 'ajeno')
            s.texto(x, H - aba + 20, num(v, 1 if v < 1 else 0) + ' s', 12, ancla='middle')
    s.texto((izq + A - der) / 2, H - 14, f'Segundos de procesador para {verbo} una hora de música, un hilo '
            '(escala logarítmica)', 12.5, ancla='middle')
    borde = sorted((c for c in datos if datos[c]['en_' + que]), key=lambda c: (datos[c][que], -datos[c]['tam']))
    pts = [(X(datos[borde[0]][que]), arr)]
    for c in borde:
        pts += [(X(datos[c][que]), pts[-1][1] if len(pts) > 1 else Y(datos[c]['tam'])),
                (X(datos[c][que]), Y(datos[c]['tam']))]
    pts.append((A - der, pts[-1][1]))
    s.trazo(pts, 'linea', 1.5, 'opacity="0.75"')
    for c, f in datos.items():
        if compresores[c]['propio'] == '0':
            s.ajeno(X(f[que]), Y(f['tam']), compresores[c]['nombre'])
    for c, f in datos.items():
        if c in ROTULOS[que]:
            dx, dy, ancla = ROTULOS[que][c]
            propio = compresores[c]['propio'] == '1'
            x, y = X(f[que]), Y(f['tam'])
            if propio and que == 'leer' and dx < -20:
                s.linea(x - 8, y, x + dx + 5, y + dy - 4, 'texto')
            s.texto(x + dx, y + dy, compresores[c]['nombre'], 13 if propio else 12,
                    'tinta' if propio else 'texto', 600 if propio else 400, ancla)
    for c, f in datos.items():
        if compresores[c]['propio'] == '1':
            s.propio(X(f[que]), Y(f['tam']), compresores[c]['nombre'])
    lx = A - 330
    s.propio(lx, 72, r=5)
    s.texto(lx + 11, 76, 'de este proyecto')
    s.ajeno(lx + 122, 72)
    s.texto(lx + 132, 76, 'ajenos')
    s.trazo([(lx + 186, 72), (lx + 208, 72)], 'linea', 1.5)
    s.texto(lx + 215, 76, 'frontera')
    s.guardar(f'frontera-{verbo}-{tema}.svg')


def camino(tema, todas):
    pasos = leer('camino.csv')
    A, H = 860, 480
    izq, der, arr, aba = 62, 30, 74, 58
    X = lambda v: izq + (A - izq - der) * (v - .7) / (2.5 - .7)
    Y = lambda p: arr + (H - arr - aba) * (p + .09) / .96
    s = Lienzo(tema, A, H, 'De Junco 1 a Junco compacto',
               'Cada punto agrega una pieza a la anterior: tamaño ahorrado y tiempo de compresión.')
    s.texto(20, 30, 'El camino: qué agregó cada pieza', 17, 'tinta', 600)
    s.texto(20, 51, 'Ahorro acumulado contra Junco 1, en %. Más abajo es más chico. 67 obras de desarrollo.', 12.5)
    for i in range(0, 9, 2):
        s.linea(izq, Y(i / 10), A - der, Y(i / 10))
        s.texto(izq - 9, Y(i / 10) + 4, num(i / 10, 1) + ' %', 12, ancla='end')
    for v in (.75, 1, 1.25, 1.5, 1.75, 2, 2.25, 2.5):
        s.linea(X(v), H - aba, X(v), H - aba + 5, 'ajeno')
        s.texto(X(v), H - aba + 20, num(v, 2).rstrip('0').rstrip(',') + '×', 12, ancla='middle')
    s.linea(izq, H - aba, A - der, H - aba, 'ajeno')
    s.texto((izq + A - der) / 2, H - 14, 'Tiempo al comprimir, en veces el de Junco 1', 12.5, ancla='middle')
    P = [(X(float(r['escribir_veces_junco1'])), Y(float(r['ahorro_pct']))) for r in pasos]
    s.trazo(P[:5], 'linea', 2)
    s.trazo(P[4:], 'ajeno', 2)
    lugar = [(13, 5, 'start'), (0, -13, 'middle'), (13, 4, 'start'), (13, 2, 'start'), (13, -8, 'start'),
             (0, -13, 'middle'), (40, 27, 'end')]
    for r, (x, y), (dx, dy, ancla) in zip(pasos, P, lugar):
        i = int(r['paso'])
        perfil = i in (0, 4, 6)
        if perfil:
            s.propio(x, y, r['nombre'], 7)
        else:
            s.p.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="4.5" fill="{s.t["tinta"]}" stroke="{s.t["fondo"]}" '
                       'stroke-width="2"/>')
        s.texto(x + dx, y + dy, r['nombre'], 13 if perfil else 12.5, 'tinta' if perfil else 'texto',
                600 if perfil else 400, ancla)
    a, j = todas['arco1'], todas['junco']
    for i, linea in enumerate(('Arco 1 queda fuera de esta escala: en el examen',
                               f'ahorró {num(100 * (1 - a["tam"] / j["tam"]), 2)} % contra Junco 1 y tardó '
                               f'{num(a["escribir"] / j["escribir"], 1)} veces al comprimir.')):
        s.texto(izq + 12, H - aba - 34 + 17 * i, linea, 12.5)
    s.guardar(f'camino-{tema}.svg')


def por_obra(tema, obras):
    v = sorted(((100 * (1 - int(o['normal']) / int(o['flac8'])), o['repetitiva'] == '1', o['obra']) for o in obras),
               reverse=True)
    A, H = 860, 380
    izq, der, arr, aba = 62, 24, 74, 40
    Y = lambda p: H - aba - (H - arr - aba) * p / 60
    paso = (A - izq - der) / len(v)
    s = Lienzo(tema, A, H, 'Ahorro de Junco compacto contra FLAC -8, obra por obra',
               'Treinta y seis columnas ordenadas de mayor a menor.')
    s.texto(20, 30, 'Cuánto más chico que FLAC -8, obra por obra', 17, 'tinta', 600)
    s.texto(20, 51, 'Ahorro de Junco compacto en cada una de las 36 obras del examen, de mayor a menor.', 12.5)
    for p in range(0, 61, 20):
        s.linea(izq, Y(p), A - der, Y(p), 'ajeno' if p == 0 else 'grilla')
        s.texto(izq - 9, Y(p) + 4, f'{p} %', 12, ancla='end')
    for i, (p, rep, obra) in enumerate(v):
        x, w, h = izq + i * paso + 3, paso - 6, max(Y(0) - Y(p), 1)
        r = min(4, h, w / 2)
        s.p.append(f'<path d="M{x:.1f} {Y(0):.1f}v{-(h - r):.1f}q0 {-r:.1f} {r:.1f} {-r:.1f}h{w - 2 * r:.1f}'
                   f'q{r:.1f} 0 {r:.1f} {r:.1f}v{h - r:.1f}z" fill="{s.t["ajeno" if rep else "barra"]}">'
                   f'<title>{obra}: {num(p)} %</title></path>')
    s.texto(izq + 4 * paso + 8, Y(v[0][0]) + 12, 'En gris, las cuatro obras muy repetitivas:', 12.5, 'tinta')
    s.texto(izq + 4 * paso + 8, Y(v[0][0]) + 29, 'Junco encuentra los pasajes iguales y FLAC no los busca.', 12.5)
    mediana = statistics.median(p for p, _, _ in v)
    s.linea(izq, Y(mediana), A - der, Y(mediana), 'texto', 1.5, 'stroke-dasharray="6 4"')
    s.texto(A - der, Y(mediana) - 8, f'mediana: {num(mediana)} %', 12.5, 'tinta', ancla='end')
    s.texto((izq + A - der) / 2, H - 14, 'Cada columna es una obra', 12.5, ancla='middle')
    s.guardar(f'por-obra-{tema}.svg')


# ---------------------------------------------------------------- Junco por unidades

PERFILES = ('minimo', 'rapido', 'medio', 'normal', 'fuerte')
NOMBRE = dict(minimo='mínimo', rapido='rápido')
NIVELES = tuple(f'flac{n}' for n in range(9))


def cargar_unidades():
    """Suma las 67 obras. Tamaño en % de FLAC -8; trabajo en instrucciones y ciclos por par."""
    filas = leer('unidades_desarrollo.csv')
    obras = {}
    for f in filas:
        obras.setdefault(f['obra'], {})[f['codec']] = f
    pares = sum(int(o['normal']['pares']) for o in obras.values())
    suma = lambda c, k: sum(int(o[c][k]) for o in obras.values())
    r = {c: dict(tam=100 * suma(c, 'bytes') / suma('flac8', 'bytes'),
                 **{k: suma(c, k) / pares for k in ('instrucciones', 'ciclos', 'instrucciones_escalar', 'ciclos_escalar')})
         for c in PERFILES + NIVELES}
    def domina(o, a, b, k):
        t = 'bytes_escalar' if k.endswith('escalar') else 'bytes'  # FLAC da archivos apenas distintos sin SIMD
        return int(o[a][t]) < int(o[b][t]) and int(o[a][k]) < int(o[b][k])
    # Para cada nivel de FLAC, en cuántas obras hay un perfil más chico y con menos trabajo a la vez.
    cubre = {n: {k: sum(any(domina(o, p, n, k) for p in PERFILES) for o in obras.values())
                 for k in ('instrucciones', 'ciclos', 'instrucciones_escalar', 'ciclos_escalar')} for n in NIVELES}
    return r, cubre, len(obras)


def frontera_unidades(tema, datos, cubre, cuantas):
    A, H = 860, 500
    izq, der, arr, aba = 62, 30, 84, 58
    x0, x1, y0, y1 = 80, 1000, 96.4, 111.5
    X = lambda v: izq + (A - izq - der) * math.log(v / x0) / math.log(x1 / x0)
    Y = lambda p: H - aba - (H - arr - aba) * (p - y0) / (y1 - y0)
    s = Lienzo(tema, A, H, 'Junco por unidades contra los nueve niveles de FLAC',
               'Los cinco perfiles de Junco quedan abajo y a la izquierda de los nueve niveles de FLAC.')
    s.texto(20, 30, 'Junco por unidades contra los nueve niveles de FLAC, al comprimir', 17, 'tinta', 600)
    s.texto(20, 51, f'Tamaño total de {cuantas} obras, con FLAC -8 = 100. Más abajo es más chico; más a la izquierda, menos trabajo.', 12.5)
    for p in range(98, 112, 2):
        s.linea(izq, Y(p), A - der, Y(p))
        s.texto(izq - 9, Y(p) + 4, str(p), 12, ancla='end')
    s.linea(izq, H - aba, A - der, H - aba, 'ajeno')
    for v in (100, 200, 300, 500, 1000):
        s.linea(X(v), H - aba, X(v), H - aba + 5, 'ajeno')
        s.texto(X(v), H - aba + 20, num(v, 0), 12, ancla='middle' if v < x1 else 'end')
    s.texto((izq + A - der) / 2, H - 14, 'Instrucciones por cada par de muestras, un hilo (escala logarítmica)', 12.5, ancla='middle')
    s.trazo([(X(datos[c]['instrucciones']), Y(datos[c]['tam'])) for c in sorted(NIVELES, key=lambda c: datos[c]['instrucciones'])], 'ajeno', 1.5)
    s.trazo([(X(datos[c]['instrucciones']), Y(datos[c]['tam'])) for c in PERFILES], 'linea', 2)
    lugar = dict(flac0=(9, 4, 'start'), flac1=(9, 2, 'start'), flac2=(9, 4, 'start'), flac3=(-9, 4, 'end'), flac4=(4, -10, 'start'), flac5=(0, -11, 'middle'),
                 flac6=(0, -11, 'middle'), flac7=(0, 20, 'middle'), flac8=(0, -11, 'middle'))
    for c in NIVELES:
        x, y = X(datos[c]['instrucciones']), Y(datos[c]['tam'])
        s.ajeno(x, y, f'FLAC -{c[4:]}')
        dx, dy, ancla = lugar[c]
        s.texto(x + dx, y + dy, f'FLAC -{c[4:]}' if c in ('flac0', 'flac5', 'flac8') else f'-{c[4:]}', 12, ancla=ancla)
    for c in PERFILES:
        x, y = X(datos[c]['instrucciones']), Y(datos[c]['tam'])
        s.propio(x, y, f'Junco {NOMBRE.get(c, c)}')
        dx, dy, ancla = {'minimo': (12, 5, 'start'), 'rapido': (-11, 14, 'end')}.get(c, (0, 23, 'middle'))
        s.texto(x + dx, y + dy, NOMBRE.get(c, c), 13, 'tinta', 600, ancla)
    lx = A - 250
    s.propio(lx, 72, r=5)
    s.texto(lx + 11, 76, 'Junco por unidades')
    s.ajeno(lx + 146, 72)
    s.texto(lx + 156, 76, 'FLAC 1.5.0')
    s.guardar(f'frontera-unidades-{tema}.svg')


def confirmacion(tema):
    filas = leer('confirmacion_unidades.csv')
    medidas = [('Tamaño', lambda f: int(f['bytes']) / int(f['flac']))] + [
        (n, lambda f, k=k: float(f[k])) for n, k in (('Instrucciones al comprimir', 'comprimir_ins'), ('Memoria al comprimir', 'comprimir_mem'),
                                                     ('Instrucciones al leer', 'leer_ins'), ('Memoria al leer', 'leer_mem'))]
    A, H = 860, 360
    izq, der, arr, aba = 196, 92, 84, 52
    X = lambda v: izq + (A - izq - der) * (v - .3) / (1.05 - .3)
    s = Lienzo(tema, A, H, 'Junco normal contra FLAC -8 en las 45 obras de confirmación',
               'En las cinco medidas, todas las obras quedan a la izquierda del empate.')
    s.texto(20, 30, 'Las 45 obras de confirmación, una por una', 17, 'tinta', 600)
    s.texto(20, 51, 'Junco normal dividido FLAC -8. Cada punto es una obra; a la izquierda del 1, gana Junco.', 12.5)
    for v in (.4, .6, .8, 1):
        s.linea(X(v), arr - 8, X(v), H - aba, 'tinta' if v == 1 else 'grilla', 1.5 if v == 1 else 1)
        s.texto(X(v), H - aba + 20, num(v, 1) if v < 1 else '1, empate', 12, ancla='middle')
    s.texto(A - 20, 76, 'promedio', 12, ancla='end')
    for i, (nombre, f) in enumerate(medidas):
        y = arr + 22 + i * 44
        v = sorted(f(x) for x in filas)
        s.texto(izq - 14, y + 4, nombre, 13, 'tinta', ancla='end')
        for x in v:
            s.p.append(f'<circle cx="{X(x):.1f}" cy="{y:.1f}" r="5" fill="{s.t["barra"]}" fill-opacity="0.45"/>')
        m = statistics.mean(v)
        s.linea(X(m), y - 12, X(m), y + 12, 'tinta', 2.5)
        s.texto(A - 20, y + 4, num(m, 3), 13, 'tinta', 600, 'end')
    s.texto((izq + A - der) / 2, H - 10, 'La raya marca el promedio', 12, ancla='middle')
    s.guardar(f'confirmacion-{tema}.svg')


def tablas_unidades(datos, cubre, cuantas):
    print('| | Tamaño contra FLAC -8 | Instrucciones por par | Ciclos por par | Instrucciones, sin SIMD | Ciclos, sin SIMD |\n|---|---:|---:|---:|---:|---:|')
    for c in PERFILES + NIVELES:
        d = datos[c]
        n = f'**{NOMBRE.get(c, c)}**' if c in PERFILES else f'FLAC -{c[4:]}'
        print(f'| {n} | {"+" if d["tam"] >= 100 else "−"}{num(abs(d["tam"] - 100), 2)} % | ' + ' | '.join(
            num(d[k], 0) for k in ('instrucciones', 'ciclos', 'instrucciones_escalar', 'ciclos_escalar')) + ' |')
    print(f'\n| Obras, de {cuantas}, con algún perfil más chico y con menos trabajo | ' + ' | '.join(f'-{n}' for n in range(9)) + ' |\n|---|' + '---:|' * 9)
    for t, k in (('Instrucciones', 'instrucciones'), ('Ciclos', 'ciclos'), ('Instrucciones, sin SIMD', 'instrucciones_escalar'), ('Ciclos, sin SIMD', 'ciclos_escalar')):
        print(f'| {t} | ' + ' | '.join(str(cubre[n][k]) for n in NIVELES) + ' |')
    a = leer('unidades_acceso.csv')
    print('\n| Bytes que hay que bajar, promedio | Junco por unidades | FLAC -8 | Obras en que gana Junco |\n|---|---:|---:|---:|')
    for t, k in (('Empezar a sonar', 'abrir'), ('Saltar a un punto', 'salto'), ('Peor salto de cada obra', 'salto_peor')):
        u, f = [float(r[k]) for r in a], [float(r[k + '_flac']) for r in a]
        print(f'| {t} | {num(statistics.mean(u), 0)} | {num(statistics.mean(f), 0)} | {sum(x < y for x, y in zip(u, f))} de {len(a)} |')
    n, f8 = ({r['obra']: int(r['bytes']) for r in leer('unidades_desarrollo.csv') if r['codec'] == c} for c in ('normal', 'flac8'))
    k = sum(int(r['bytes_compacto']) for r in a)
    print(f'\nEn las {len(a)} obras: normal ocupa {num(100 * sum(n.values()) / k - 100, 2)} % más que compacto; '
          f'compacto, {num(100 - 100 * k / sum(f8.values()), 2)} % menos que FLAC -8.')


# ---------------------------------------------------------------- tablas

def tablas(todas, sin, compresores):
    print('| Compresor | Tamaño sin las 4 | Comprimir | Leer | Tamaño, 36 obras | Comprimir | Leer | Rondas |')
    print('|---|---:|---:|---:|---:|---:|---:|---:|')
    for c in sorted(sin, key=lambda c: sin[c]['tam']):
        n = compresores[c]['nombre']
        n = f'**{n}**' if compresores[c]['propio'] == '1' else n
        a, b = sin[c], todas[c]
        print(f'| {n} | {num(a["tam"], 2)} % | {num(a["escribir"])} | {num(a["leer"])} | {num(b["tam"], 2)} % | '
              f'{num(b["escribir"])} | {num(b["leer"])} | {compresores[c]["rondas"]} |')


def main():
    obras, compresores, tiempos = cargar()
    todas = frontera(obras, compresores, tiempos)
    comprobar(todas)
    sin = frontera([o for o in obras if o['repetitiva'] == '0'], compresores, tiempos)
    unidades = cargar_unidades()
    if sys.argv[1:] == ['tablas']:
        tablas(todas, sin, compresores)
        print()
        return tablas_unidades(*unidades)
    SALIDA.mkdir(parents=True, exist_ok=True)
    for tema in TEMAS:
        nube(tema, 'escribir', sin, compresores)
        nube(tema, 'leer', sin, compresores)
        camino(tema, todas)
        por_obra(tema, obras)
        frontera_unidades(tema, *unidades)
        confirmacion(tema)
    print(f'{len(list(SALIDA.glob("*.svg")))} gráficos en {SALIDA.relative_to(RAIZ)}')


if __name__ == '__main__':
    main()

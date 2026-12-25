#!/usr/bin/env python3
"""Pruebas de Junco. Las corre el Makefile.

    probar.py construido                          make probar
    probar.py construido --rutas                  make probar-rutas: sin SIMD y x86-64
    probar.py construido --rutas x86              una sola: escalar o x86; se pueden correr a la vez
    probar.py construido --fuzz 900 --semilla 1   make fuzz
"""
import argparse, os, platform, shutil, signal, struct, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from zlib import crc32

AQUI = Path(__file__).resolve().parent
NUCLEOS = os.cpu_count() or 2
PERFILES = ("compacto", "compacto-fuerte", "minimo", "rapido", "medio", "normal", "fuerte")
fallas = []


def falla(que):
    fallas.append(que)
    print("FALLA:", que, flush=True)


def correr(*orden, limite=600, entorno=None):
    try:
        return subprocess.run([str(x) for x in orden], capture_output=True, timeout=limite, env={**os.environ, **(entorno or {})})
    except subprocess.TimeoutExpired as e:
        return subprocess.CompletedProcess(orden, 124, e.stdout or b"", b"se paso del tiempo")


def texto(r):
    return (r.stdout + r.stderr).decode("utf-8", "replace").strip()


class Etapa:
    def __init__(self, nombre):
        self.nombre = nombre

    def __enter__(self):
        self.t, self.n = time.time(), len(fallas)

    def __exit__(self, tipo, valor, _):
        if tipo:
            falla(f"{self.nombre}: {valor!r}")
        print(f"{'mal ' if len(fallas) > self.n else 'bien'} {time.time() - self.t:6.1f} s  {self.nombre}", flush=True)
        return tipo is None or issubclass(tipo, Exception)


# ---------------------------------------------------------------- huellas del laboratorio
def huellas(b, tmp, envolver=(), entorno=None, hilos=(1, 8)):
    """Las señales de cinco minutos tienen que dar los archivos de referencia, byte por byte, con cualquier cantidad de hilos."""
    for bits in (16, 24):
        r = correr(b / "prueba_medidor", "senal", tmp / f"senal{bits}.wav", bits, 5)
        if r.returncode:
            return falla("no se pudo armar la señal: " + texto(r))
    casos = [(p, n, h) for p in PERFILES for n in (16, 24) for h in (hilos if p.startswith("compacto") else hilos[:1])]

    def uno(c):
        p, bits, h = c
        z, w = tmp / f"{p}{bits}.{h}.petal", tmp / f"{p}{bits}.{h}.wav"
        r = correr(*envolver, b / "junco", p, tmp / f"senal{bits}.wav", z, h, entorno=entorno)
        if r.returncode:
            return falla(f"huella {c}: {texto(r)}")
        linea = f"{p} {bits} bits, 5 minutos: " + texto(correr(b / "prueba_medidor", "huella", z))
        r = correr(*envolver, b / "junco", "leer", z, w, h, entorno=entorno)
        if r.returncode or correr("cmp", "-s", tmp / f"senal{bits}.wav", w).returncode:
            falla(f"{c}: el audio leído no es idéntico. {texto(r)}")
        z.unlink()
        w.unlink(missing_ok=True)
        return linea

    with ThreadPoolExecutor(4) as e:
        dadas = {x for x in e.map(uno, casos) if x}
    ref = set((AQUI / "huellas_referencia.txt").read_text("utf-8").split("\n")) - {""}
    if dadas != ref:
        falla(f"las huellas no son las de referencia: {sorted(dadas ^ ref)}")
    for bits in (16, 24):
        (tmp / f"senal{bits}.wav").unlink()


def compacto24(b, tmp):
    """Con dos bloques se activa la cascada de octavas. Comparar los bytes y el PCM por separado."""
    nombre = "largo8192_24"
    wav = tmp / (nombre + ".wav")
    subprocess.run([b / "prueba_biblioteca", "senal", nombre, wav], check=True)
    lector = AQUI.parent / "herramientas" / "lector_referencia.py"
    original = wav.read_bytes()
    ref = (AQUI / "huellas_sinteticas.txt").read_text().splitlines()
    for perfil in ("compacto", "compacto-fuerte"):
        base = None
        for ruta in ("escalar", "sse2", "sse41", "avx2"):
            z = tmp / f"{perfil}.{ruta}.petal"
            w = z.with_suffix(".wav")
            subprocess.run([b / "junco", perfil, wav, z, "1"], check=True,
                           env={**os.environ, "PETAL_SIMD": ruta})
            datos = z.read_bytes()
            if base is None:
                base = datos
            if datos != base:
                falla(f"{perfil} {ruta}: el archivo difiere del escalar ({len(datos)} vs {len(base)} bytes)")
            crc = f"{crc32(datos):08x}"
            if f"{nombre} {perfil} {crc32(original):08x} {crc}" not in ref:
                falla(f"{perfil} {ruta}: huella {crc}, inicio {datos[32:64].hex()}")
            r = correr(sys.executable, lector, z, w)
            if r.returncode or w.read_bytes() != original:
                falla(f"{perfil} {ruta}: el lector de referencia no recuperó el WAV. {texto(r)}")


def biblioteca(b, tmp, entorno=None, limite=900):
    d = Path(tempfile.mkdtemp(dir=tmp))
    r = correr(b / "prueba_biblioteca", "todo", d, AQUI / "huellas_sinteticas.txt", limite=limite, entorno=entorno)
    print(texto(r)[:6000])
    if r.returncode:
        falla(f"biblioteca (salida {r.returncode})")
    shutil.rmtree(d, ignore_errors=True)


# ---------------------------------------------------------------- programa: WAV, destinos y etiquetas
def trozo(nombre, datos):
    return nombre + struct.pack("<I", len(datos)) + datos + b"\0" * (len(datos) & 1)


def wav(pcm, bits=16, hz=44100, canales=2, tipo=1, antes=b"", despues=b"", extensible=None, validos=None, largo=None, cola_fmt=b""):
    k = canales * bits // 8
    f = struct.pack("<HHIIHH", 0xFFFE if extensible else tipo, canales, hz, hz * k, k, bits) + cola_fmt
    if extensible:
        f += struct.pack("<HHI", 22, validos or bits, 3) + struct.pack("<H", tipo) + extensible
    datos = b"data" + struct.pack("<I", len(pcm) if largo is None else largo) + pcm + b"\0" * (len(pcm) & 1)
    c = b"WAVE" + trozo(b"fmt ", f) + antes + datos + despues
    return b"RIFF" + struct.pack("<I", len(c)) + c


GUID = bytes((0, 0, 0, 0, 16, 0, 128, 0, 0, 170, 0, 56, 155, 113))


def programa(b, tmp, perfil):
    j = b / "junco"
    d = Path(tempfile.mkdtemp(dir=tmp))
    p16 = b"".join(struct.pack("<hh", (i * 37) % 9001 - 4500, (i * i) % 7001 - 3500) for i in range(5000))
    p24 = b"".join(((i * 7919) % 12000001 - 6000000).to_bytes(3, "little", signed=True) for i in range(10000))
    n = 0

    def comprimir(datos, destino="s.petal", *mas):
        (d / "e.wav").write_bytes(datos)
        (d / destino).unlink(missing_ok=True)
        return correr(j, *(mas or (perfil,)), d / "e.wav", d / destino)

    # Los que se aceptan vuelven como WAV clásico con el mismo PCM.
    buenos = {
        "clásico": (wav(p16), p16, 16), "clásico de 24": (wav(p24, 24), p24, 24),
        "extensible": (wav(p16, extensible=GUID), p16, 16), "extensible de 24": (wav(p24, 24, extensible=GUID), p24, 24),
        "fmt de 18 bytes": (wav(p16, cola_fmt=b"\0\0"), p16, 16),
        "trozos antes": (wav(p16, antes=trozo(b"LIST", b"INFOabc") + trozo(b"JUNK", b"x" * 4097) + trozo(b"bext", b"")), p16, 16),
        "trozos después": (wav(p24, 24, despues=trozo(b"LIST", b"INFO") + b"resto"), p24, 24),
        "una muestra": (wav(p16[:4]), p16[:4], 16), "8 kHz": (wav(p16, hz=8000), p16, 16), "384 kHz": (wav(p24, 24, hz=384000), p24, 24),
    }
    for nombre, (datos, pcm, bits) in buenos.items():
        n += 1
        hz = struct.unpack_from("<I", datos, 24)[0]
        r = comprimir(datos)
        (d / "v.wav").unlink(missing_ok=True)
        v = correr(j, "leer", d / "s.petal", d / "v.wav")
        if r.returncode or v.returncode or (d / "v.wav").read_bytes() != wav(pcm, bits, hz):
            falla(f"WAV {nombre}: {texto(r)} {texto(v)}")
        elif texto(correr(j, "comprobar", d / "s.petal")) != "íntegro":
            falla(f"comprobar {nombre}")
        elif ("por unidades" in texto(correr(j, "info", d / "s.petal"))) == perfil.startswith("compacto"):
            falla(f"info no dice bien el formato: {nombre}")
    formato = "Se requiere un WAV PCM estéreo de 16 o 24 bits"
    malos = {
        "mono": (wav(p16, canales=1), formato), "cinco canales": (wav(p16, canales=5), formato), "float": (wav(p16 * 2, 32, tipo=3), formato),
        "float extensible": (wav(p16 * 2, 32, tipo=3, extensible=GUID), formato), "8 bits": (wav(p16, 8), formato), "32 bits": (wav(p16 * 2, 32), formato),
        "20 bits en 24": (wav(p24, 24, extensible=GUID, validos=20), formato), "extensible con otro GUID": (wav(p16, extensible=GUID[::-1]), formato),
        "ADPCM": (wav(p16, tipo=2), formato), "7999 Hz": (wav(p16, hz=7999), "Formato de audio inválido"), "384001 Hz": (wav(p16, hz=384001), "Formato de audio inválido"),
        "sin muestras": (wav(b""), "Formato de audio inválido"), "media muestra": (wav(p16[:-1]), "Formato de audio inválido"),
        "largo de más": (wav(p16, largo=len(p16) + 4), "Contenido WAV incompleto"), "largo de transmisión": (wav(p16, largo=0xFFFFFFFF), "Formato de audio inválido"),
        "largo de 2,5 GiB": (wav(p16, largo=0xA0000000), "Contenido WAV incompleto"),
        "RF64": (b"RF64" + wav(p16)[4:], "Se requiere un WAV RIFF"), "vacío": (b"", "Entrada incompleta"), "texto": (b"hola " * 99, "Se requiere un WAV RIFF"),
        "data antes que fmt": (b"RIFF\0\0\0\0WAVE" + trozo(b"data", p16), "Formato de audio inválido"), "fmt corto": (b"RIFF\0\0\0\0WAVE" + trozo(b"fmt ", b"x" * 15), "Falta el formato WAV"),
        "trozo enorme": (wav(p16, antes=b"JUNK\xff\xff\xff\xff"), "Entrada incompleta"),
    }
    entero = wav(p16)
    for k in list(range(0, 44)) + [45, 46, 1000, len(entero) - 1]:
        malos[f"cortado en {k}"] = (entero[:k], "")
    for nombre, (datos, mensaje) in malos.items():
        n += 1
        r = comprimir(datos)
        t = texto(r)
        if r.returncode != 1 or not t or mensaje not in t or (d / "s.petal").exists():
            falla(f"WAV {nombre}: salida {r.returncode}, «{t}», destino {(d / 's.petal').exists()}")
    # El destino existente no se pisa, ni cuando la entrada es mala ni cuando es buena.
    comprimir(entero)
    bueno = (d / "s.petal").read_bytes()
    (d / "ya").write_bytes(b"no tocar")
    (d / "roto").write_bytes(bueno[:-3])
    casos = [(d / "e.wav", d / "ya"), ("normal", d / "e.wav", d / "ya"), ("fuerte", d / "e.wav", d / "ya", 4), ("compacto", d / "e.wav", d / "ya", 4), ("leer", d / "s.petal", d / "ya"), ("leer", d / "roto", d / "ya"),
             (d / "e.wav", d / "e.wav"), ("leer", d / "s.petal", d / "s.petal")]
    for c in casos:
        n += 1
        r = correr(j, *c)
        if r.returncode != 1 or "ya existe" not in texto(r) or (d / "ya").read_bytes() != b"no tocar" or (d / "e.wav").read_bytes() != entero or (d / "s.petal").read_bytes() != bueno:
            falla(f"pisó el destino o no avisó: {c} {texto(r)}")
    for c in [("leer", d / "roto", d / "nada"), (d / "no_hay.wav", d / "nada"), ("leer", d / "no_hay", d / "nada"), (d, d / "nada"), ("leer", d, d / "nada"), ("comprobar", d / "roto"), ("info", d / "roto"),
              ("comprobar", d), ("info", d / "no_hay"), ("normal", d / "e.wav", d / "nada", 0), ("normal", d / "e.wav", d / "nada", 33), ("normal", d / "e.wav", d / "nada", "2x"), ("inventado", d / "e.wav", d / "nada"),
              (d / "e.wav", d / "no" / "hay"), ("etiquetar", d / "roto", "TITLE=x"), ("etiquetar", d / "e.wav"), ("etiquetar", d / "s.petal", "title=x"), ("etiquetar", d / "s.petal", "COVER=@" + str(d / "no_hay"))]:
        n += 1
        r = correr(j, *c)
        if r.returncode != 1 or not texto(r) or (d / "nada").exists() or (d / "s.petal").read_bytes() != bueno:
            falla(f"tenía que fallar con un mensaje: {c}: {r.returncode} {texto(r)}")
    for c in [(), ("nada",), ("etiquetar", d / "s.petal", "SIN_IGUAL"), ("etiquetar", d / "s.petal", "=x")]:
        n += 1
        if correr(j, *c).returncode != 2:
            falla(f"uso: {c}")
    # Etiquetas desde el programa.
    tapa = bytes(range(256)) * 50
    (d / "tapa").write_bytes(tapa)
    r = correr(j, "etiquetar", d / "s.petal", "TITLE=Ñandú 🎵", "ARTIST=a=b", "COVER=@" + str(d / "tapa"), "COMMENT=\x1b[2Jx")
    t = texto(correr(j, "info", d / "s.petal"))
    if r.returncode or "TITLE=Ñandú 🎵" not in t or "ARTIST=a=b" not in t or f"COVER: {len(tapa)} bytes" not in t or tapa not in (d / "s.petal").read_bytes():
        falla("etiquetar: " + texto(r) + t)
    if "\x1b" in t:
        falla("info manda a la terminal los caracteres de control de una etiqueta ajena")
    (d / "v.wav").unlink(missing_ok=True)
    correr(j, "leer", d / "s.petal", d / "v.wav")
    if (d / "v.wav").read_bytes() != entero:
        falla("con etiquetas el WAV cambia")
    correr(j, "etiquetar", d / "s.petal")
    if (d / "s.petal").read_bytes() != bueno:
        falla("quitar las etiquetas no deja el archivo original")
    print(f"  programa, {perfil}: {n + 4} casos")
    shutil.rmtree(d)


# ---------------------------------------------------------------- daño
def corpus(b, tmp):
    c = tmp / "corpus"
    if not c.exists():
        c.mkdir()
        r = correr(b / "prueba_danio", "corpus", c)
        print(texto(r))
        if r.returncode:
            falla("no se pudo armar el corpus")
    return c


def sistematico(b, c, tmp):
    r = correr(b / "prueba_danio", "sistematico", c, tempfile.mkdtemp(dir=tmp))
    print(texto(r)[:4000])
    if r.returncode:
        falla(f"daño sistemático (salida {r.returncode})")


def ensayar(b, c, tmp, semilla, procesos, casos=0, segundos=0, limite_mib=1024, guardar=None, entorno=None):
    """Varios procesos con semillas distintas. Un caso que rompe queda guardado."""
    entorno = {"UBSAN_OPTIONS": "print_stacktrace=1", "ASAN_OPTIONS": "allocator_may_return_null=1", "DANIO_LIMITE": "60", **(entorno or {})}

    def uno(i):
        t = Path(tempfile.mkdtemp(dir=tmp))
        r = correr(b / "prueba_danio", "ensayar", c, t, semilla + i, casos, segundos, limite=segundos + 900, entorno=entorno)
        if r.returncode:
            motivo = signal.Signals(-r.returncode).name if r.returncode < 0 else f"salida {r.returncode}"
            if motivo == "SIGALRM":
                motivo = "se colgó"
            destino = (guardar or b / "fallas") / f"semilla{semilla + i}.petal"
            destino.parent.mkdir(parents=True, exist_ok=True)
            if (t / "caso.petal").exists():
                shutil.copy(t / "caso.petal", destino)
            falla(f"daño, semilla {semilla + i}: {motivo}. El caso quedó en {destino}\n{texto(r)[-3000:]}")
            return None
        shutil.rmtree(t, ignore_errors=True)
        return [float(x) for x in r.stdout.split()]

    with ThreadPoolExecutor(procesos) as e:
        r = [x for x in e.map(uno, range(procesos)) if x]
    if not r:
        return
    s = [int(sum(x[k] for x in r)) for k in range(6)]
    peor, mib = max(x[6] for x in r), max(x[7] for x in r)
    print(f"  {s[0]} archivos dañados: {s[1]} abren, {s[2]} lecturas al azar bien, {s[3]} se leen enteros ({s[4]} con el CRC final corregido, {s[5]} con PCM distinto entre lectores); el más lento {peor:.2f} s, pico {mib:.0f} MiB")
    if mib > limite_mib:
        falla(f"un archivo dañado hizo reservar {mib:.0f} MiB")


# ---------------------------------------------------------------- rutas de compilación
def rutas(base, tmp, cuales):
    mac, x86 = platform.system() == "Darwin", platform.machine() in ("x86_64", "AMD64")
    clang = b"clang" in correr(os.environ.get("CXX", "c++"), "--version").stdout
    sin = "-fno-vectorize -fno-slp-vectorize" if clang else "-fno-tree-vectorize -fno-tree-slp-vectorize"
    lista = {"escalar": (f"-DPETAL_SIN_SIMD {sin}", ["nativo"])}
    niveles = ["escalar", "sse2", "sse41", "avx2"]
    if mac and not x86:
        if correr("arch", "-x86_64", "/usr/bin/true").returncode:
            print("  sin Rosetta: no se prueba x86-64")
        else:
            lista["x86"] = ("-arch x86_64 -march=x86-64", niveles)
    elif x86:
        lista["x86"] = ("-march=x86-64", niveles)
    for nombre, (extra, modos) in lista.items():
        if cuales not in ("todas", nombre):
            continue
        b = base / f"ruta_{nombre}"
        with Etapa(f"compilar la ruta {nombre}"):
            r = correr("make", "--no-print-directory", f"-j{NUCLEOS}", f"B={b}", f"EXTRA={extra}", "binarios-de-prueba", limite=1800)
            if r.returncode:
                falla(texto(r)[-3000:])
                continue
        for m in modos:
            e = {} if m == "nativo" else {"PETAL_SIMD": m}
            with Etapa(f"huellas, {nombre} {m}"):
                huellas(b, tmp, entorno=e, hilos=(1, 3))
            with Etapa(f"biblioteca, {nombre} {m}"):
                biblioteca(b, tmp, entorno=e)
            with Etapa(f"daño, {nombre} {m}"):
                ensayar(b, corpus(base, tmp), tmp, 500, NUCLEOS, casos=400, guardar=base / "fallas", entorno=e)
    gmalloc = Path("/usr/lib/libgmalloc.dylib")
    if mac and cuales != "x86":
        with Etapa("daño con libgmalloc: una página prohibida después de cada bloque de memoria"):
            ensayar(base, corpus(base, tmp), tmp, 900, NUCLEOS, casos=60, limite_mib=1 << 20, entorno={"DYLD_INSERT_LIBRARIES": str(gmalloc), "MallocStackLogging": "0"})


def main():
    p = argparse.ArgumentParser()
    p.add_argument("construido", type=Path)
    p.add_argument("--rutas", nargs="?", const="todas", choices=["todas", "escalar", "x86"])
    p.add_argument("--fuzz", type=float, default=0)
    p.add_argument("--semilla", type=int, default=1)
    a = p.parse_args()
    b = a.construido.resolve()
    c = b / "cuidadoso"
    inicio = time.time()
    with tempfile.TemporaryDirectory(prefix="junco_pruebas_") as t:
        tmp = Path(t)
        if a.rutas:
            if not (b / "prueba_danio").exists():
                correr("make", f"-j{NUCLEOS}", f"B={a.construido}", "binarios-de-prueba", limite=1800)
            rutas(b, tmp, a.rutas)
        elif a.fuzz:
            with Etapa(f"daño al azar durante {a.fuzz:.0f} s"):
                ensayar(c, corpus(b, tmp), tmp, a.semilla, NUCLEOS, segundos=a.fuzz, limite_mib=1 << 20)
        else:
            with Etapa("compacto de 24 bits por ruta y lector independiente"):
                compacto24(b, tmp)
            with Etapa("huellas del laboratorio, 1 y 8 hilos"):
                huellas(b, tmp)
            with Etapa("biblioteca: ida y vuelta, acceso aleatorio, hilos y etiquetas"):
                biblioteca(b, tmp)
            with Etapa("programa: WAV, destinos y etiquetas; las dos compilaciones y los dos formatos"), ThreadPoolExecutor(4) as e:
                list(e.map(lambda q: programa(q[0], tmp, q[1]), [(x, p) for x in (b, c) for p in ("normal", "compacto")]))
            with Etapa("daño sistemático"):
                sistematico(b, corpus(b, tmp), tmp)
            with Etapa("daño al azar"):
                ensayar(b, corpus(b, tmp), tmp, a.semilla, NUCLEOS, casos=500)
            with Etapa("daño al azar, compilación cuidadosa"):
                ensayar(c, corpus(b, tmp), tmp, a.semilla + 100, NUCLEOS, casos=120, limite_mib=1 << 20)
    print(f"{'HAY FALLAS: ' + str(len(fallas)) if fallas else 'Todo bien'} ({time.time() - inicio:.0f} s)")
    return bool(fallas)


if __name__ == "__main__":
    sys.exit(main())

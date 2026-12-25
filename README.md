# Junco

Junco es un formato de audio **sin pérdida**: guarda la música en un archivo más chico y al leerlo devuelve exactamente las mismas muestras, como FLAC. Este repositorio trae el programa de terminal, una biblioteca en C y un reproductor para macOS. Los archivos llevan la extensión `.petal`.

## Resultado

Junco normal contra FLAC en su nivel más alto (`-8`). 1 es empate; menos es mejor para Junco.

| Junco / FLAC -8 | Promedio | Peor obra | Obras en que pierde |
|---|---:|---:|---:|
| Tamaño | **0,979** | 0,999 | 0 de 45 |
| Instrucciones al comprimir | **0,435** | 0,515 | 0 de 45 |
| Memoria al comprimir | **0,828** | 0,846 | 0 de 45 |
| Instrucciones al leer | **0,675** | 0,790 | 0 de 45 |
| Memoria al leer | **0,810** | 0,820 | 0 de 45 |

Son 45 obras que no se usaron para diseñar esta versión, medidas una sola vez, con la regla escrita antes. Un hilo, Apple M5 Max, FLAC 1.5.0 sin su huella MD5, que le daría más trabajo. Las 45 volvieron exactas.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/graficos/confirmacion-oscuro.svg">
  <img src="docs/graficos/confirmacion-claro.svg" alt="Las 45 obras en las cinco medidas: todos los puntos quedan del lado de Junco.">
</picture>

## Estado del arte: qué se puede afirmar

**Entre todo lo que medimos, los compresores de este proyecto marcan el estado del arte en tamaño contra velocidad.** Lo sostienen dos comparaciones distintas, una por formato:

1. **Junco por unidades supera a los nueve niveles de FLAC.** Para cada nivel, de `-0` a `-8`, hay un perfil de Junco que da un archivo más chico con menos trabajo, en cada una de 67 obras.
2. **Junco compacto está en la frontera entre 33 compresores**, con OptimFROG, Monkey's Audio, WavPack, TAK, MPEG-4 ALS y otros. Ninguno de los 29 ajenos es a la vez más chico y más rápido.

El alcance es ése. Falta medir la velocidad de HALAC y de TAK oficial, falta una PC real, y el formato por unidades sólo se comparó con FLAC. No es una afirmación sobre todos los compresores que existen.

### Frontera 1: Junco por unidades contra FLAC

Comprimir más suele costar más trabajo, así que hay que mirar las dos cosas juntas. Un compresor está en la **frontera de Pareto** cuando ningún otro le gana en una sin perder en la otra.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/graficos/frontera-unidades-oscuro.svg">
  <img src="docs/graficos/frontera-unidades-claro.svg" alt="Tamaño contra instrucciones al comprimir. Los cinco perfiles de Junco quedan abajo y a la izquierda de los nueve niveles de FLAC.">
</picture>

| | Tamaño contra FLAC -8 | Instrucciones por par | Ciclos por par |
|---|---:|---:|---:|
| Junco mínimo | +2,60 % | 100 | 30 |
| Junco rápido | +0,17 % | 114 | 34 |
| Junco medio | −1,25 % | 159 | 45 |
| **Junco normal** | **−1,88 %** | **329** | **85** |
| Junco fuerte | −2,03 % | 500 | 130 |
| FLAC -0 | +10,22 % | 168 | 57 |
| FLAC -5 | +1,05 % | 283 | 82 |
| FLAC -8 | 0 | 786 | 209 |

Un par es una muestra izquierda y una derecha. Son las 67 obras de desarrollo, las mismas con las que se ajustó Junco. La ventaja se mantiene sin SIMD, las instrucciones que procesan varios números a la vez.

### Frontera 2: los 33 compresores

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/graficos/frontera-comprimir-oscuro.svg">
  <img src="docs/graficos/frontera-comprimir-claro.svg" alt="Tamaño contra tiempo al comprimir, 33 compresores. En el borde de abajo a la izquierda están Junco 1, Junco compacto, Compacto fuerte y Arco 1.">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/graficos/frontera-leer-oscuro.svg">
  <img src="docs/graficos/frontera-leer-claro.svg" alt="Tamaño contra tiempo al leer, 33 compresores. Los tres Junco empatan en tiempo y Arco 1 es más chico y más lento.">
</picture>

| | Tamaño, % del WAV | Comprimir 1 hora | Leer 1 hora |
|---|---:|---:|---:|
| **Junco compacto** | **52,40 %** | **3,0 s** | **1,2 s** |
| Junco compacto fuerte | 52,21 % | 5,4 s | 1,2 s |
| Arco 1, del laboratorio | 51,53 % | 25,1 s | 2,5 s |
| OptimFROG 10 | 52,78 % | 227,1 s | 136,1 s |
| FLAC -8 | 55,70 % | 7,0 s | 2,8 s |
| FLAC -5 | 56,23 % | 3,2 s | 2,8 s |
| TTA | 59,14 % | 2,9 s | 2,1 s |

Son 32 obras de un examen de 36: quedan afuera cuatro muy repetitivas que favorecen a Junco. Con las 36 la frontera es la misma. Este FLAC sí calcula MD5; sin eso, Junco compacto tarda 0,48 de FLAC -8 al comprimir y 0,66 al leer.

**Las dos fronteras no se mezclan:** usan otras obras y otra medida de costo. La tabla completa está en [docs/MEDICIONES.md](docs/MEDICIONES.md).

## Dos formatos, un programa

| | Por unidades | Compacto |
|---|---|---|
| Perfiles | `minimo`, `rapido`, `medio`, **`normal`**, `fuerte` | `compacto`, `compacto-fuerte` |
| Tamaño contra FLAC -8, 67 obras | 1,88 % menos (normal) | **6,86 % menos** (compacto) |
| Saltar a un punto: datos que hay que leer | **17 KB** (FLAC: 24) | cerca de 262 KB |
| Memoria al comprimir | cerca de 2 MiB | hasta 28 MiB |
| Un byte dañado afecta a | 2.048 pares, 0,05 s | un grupo de 6 s y los que lo citan |
| Conviene para | uso general, saltos, red | archivar ocupando lo mínimo |

**Normal** es el predeterminado porque le gana a FLAC en todo lo de la primera tabla. A cambio ocupa 5,35 % más que compacto en total. La mitad de las obras pierde menos de 1,8 %; las de bucles, hasta 75 %, porque compacto puede citar un pasaje anterior y las unidades no.

El programa, la biblioteca y el reproductor reconocen solos los dos.

## Cómo se llegó

1. **Junco 1.** Diecinueve generaciones de pruebas. Las primeras apostaban a osciladores y redes neuronales, y casi todo el ahorro venía de otro lado: predecir cada muestra con las anteriores, buscar pasajes repetidos y escribir los errores con un codificador muy rápido.
2. **Junco compacto.** El mismo formato con un compresor que decide mejor. En un examen con obras nuevas cumplió siete requisitos y entró en la frontera de los 33. El octavo, leer rápido sin SIMD, se retiró porque estaba mal medido.
3. **Junco por unidades.** Compacto perdía contra FLAC al abrir, al saltar y en memoria. Se rediseñó todo en unidades de 2.048 pares que se leen solas, gastando parte de la ventaja de tamaño para ganar en lo demás.

Lo que se probó y quedó afuera, con el número que lo decidió, está en [docs/INVESTIGACION.md](docs/INVESTIGACION.md).

## Uso

### Terminal

Hace falta un compilador de C++20 y `make`. No hay otras dependencias.

```sh
make                                              # deja construido/junco

construido/junco tema.wav tema.petal              # comprime con el perfil normal
construido/junco compacto tema.wav tema.petal     # más chico; saltar cuesta más
construido/junco leer tema.petal vuelta.wav       # recupera el audio
construido/junco info tema.petal                  # formato, tamaño y etiquetas
construido/junco comprobar tema.petal             # lee todo y verifica la integridad

construido/junco etiquetar tema.petal TITLE="Título" ARTIST="Artista" COVER=@tapa.jpg
construido/junco etiquetar tema.petal             # quita las etiquetas
```

El archivo de destino no puede existir. Comprimir y leer aceptan al final la cantidad de hilos, de 1 a 32: sólo acelera los compactos, y el archivo sale igual con cualquiera.

### Reproductor

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/reproductor-oscuro.png">
  <img src="docs/reproductor-claro.png" width="760" alt="Reproductor de Junco: a la izquierda un disco con la tapa en el centro y un brazo; a la derecha el título, las bandas y los controles; abajo, la lista.">
</picture>

App nativa para macOS 14 o posterior. Arrastrás archivos o carpetas y empieza a sonar.

```sh
make abrir      # la compila y la abre
make instalar   # la instala
```

- **El disco no gira.** El surco está dibujado con el volumen real de la obra y el brazo marca por dónde va. Un clic en el surco salta a ese punto; un clic en el centro reproduce o pausa.
- **Cuatro gráficos:** bandas por tercio de octava, curva del espectro con su promedio, mapa de la obra entera (también se toca para saltar) y estéreo. Los niveles de cada canal están siempre a la vista.
- **Lista de reproducción** con búsqueda, azar, repetición y M3U. Pasa de una obra a otra sin huecos cuando comparten frecuencia. Reproduce los dos formatos `.petal`, y también FLAC, WAV, AIFF, ALAC, AAC y MP3.
- **Conversor por lotes** de WAV, FLAC, AIFF y ALAC a `.petal`, con perfil normal, fuerte o compacto. Conserva etiquetas y tapa, compara el resultado con el original muestra por muestra y nunca borra ni pisa archivos.
- **Aspecto** claro u oscuro, según el sistema.

| Tecla | Acción |
|---|---|
| Z X C V B | Anterior, reproducir, pausa, detener, siguiente (las de Winamp) |
| S, R | Azar, repetir |
| J, L | Buscar en la lista, agregar archivos |
| 1 a 4 | Cambiar de gráfico |

La app se firma en tu máquina y no está notarizada por Apple. Si la copiás a otra Mac, el sistema va a pedir una autorización para abrirla.

### Biblioteca C

`make` deja también `construido/libjunco.a`. La interfaz completa está en [codec/junco.h](codec/junco.h).

```c
#include <stdio.h>
#include "junco.h"

int main(void) {
    char error[JUNCO_ERROR];
    if (!junco_comprimir("tema.wav", "tema.petal", "normal", 1, error)) {
        fprintf(stderr, "%s\n", error);
        return 1;
    }
    return 0;
}
```

```sh
cc -Icodec -c ejemplo.c && c++ ejemplo.o construido/libjunco.a -pthread -o ejemplo
```

También se puede abrir un `.petal` de cualquiera de los dos formatos, saltar a cualquier punto y leer por partes sin descomprimirlo entero. Un mismo lector no se usa desde dos hilos a la vez.

## Qué hay en el repositorio

| Carpeta | Contenido |
|---|---|
| [codec/](codec) | Programa de terminal y biblioteca. `unidades/` es el formato por unidades y `nucleo/`, el compacto |
| [app/](app) | Reproductor y conversor para macOS |
| [docs/](docs) | Explicación, especificaciones, mediciones, investigación y gráficos |
| [datos/](datos) | Resultados en CSV, obra por obra |
| [herramientas/](herramientas) | `graficos.py` rehace los gráficos y las tablas; `lector_referencia.py` lee los dos formatos en Python, sin usar el códec |
| [pruebas/](pruebas) | Pruebas del códec, archivos dañados y huellas de referencia |

`make graficos` rehace los gráficos desde `datos/` con Python 3, sin instalar nada.

## Pruebas

```sh
make probar          # ida y vuelta, biblioteca, programa y archivos dañados; dos minutos
make probar-formato  # el lector en Python contra el de C++, con señales sintéticas
make probar-app      # el reproductor, en silencio (abre la ventana)
make probar-rutas    # la variante sin SIMD y cada nivel de x86; unos seis minutos
make fuzz            # daño al azar durante SEGUNDOS=900
```

Todas pasaron en esta versión, salvo `fuzz`, que se corrió con la anterior: 348.566 archivos dañados a propósito y ninguno rompió a los lectores. Hay una configuración de integración continua para GitHub que todavía no se ejecutó allí.

## Límites

- **Solo estéreo** de 16 o 24 bits, entre 8 y 384 kHz. Mono y multicanal no están.
- **No se probó en una PC real.** Traducido por Rosetta, Junco por unidades pierde contra FLAC `-0`, `-1` y `-2` en parte de las obras. Windows, Linux y g++ no se probaron.
- **Las cifras de la primera tabla son del programa del laboratorio.** El de este repositorio escribió los mismos bytes en las seis obras comparadas, con entre 0 y 3 % más de instrucciones. En memoria la ventaja se achica: 2,1 a 2,3 MiB al comprimir contra 2,3 a 2,4 de FLAC, y **casi un empate al leer** (1,95 a 2,00 contra 2,00 a 2,03).
- **Compacto no tiene una medición válida sin SIMD.** Las que había favorecían a Junco por un error de compilación y [se retiraron](docs/MEDICIONES.md#con-y-sin-simd).
- **Hay casos en que FLAC ocupa menos:** silencio, valores constantes, ruido puro, algunos tonos de 24 bits y clips muy cortos.
- **Las 45 obras de confirmación** no se usaron para elegir esta versión, pero sí habían servido para otra variante de Junco.
- **Es un formato joven,** con pocos programas que lo abran. Conviene conservar los originales.
- La música medida es de colecciones con licencia libre o propias. Otra puede dar otro ahorro.

## Para seguir leyendo

- [Cómo funciona](docs/COMO-FUNCIONA.md): los dos algoritmos, sin suponer conocimientos previos.
- [Mediciones](docs/MEDICIONES.md): protocolos, los 33 compresores, los nueve niveles de FLAC, memoria e incertidumbre.
- [Investigación](docs/INVESTIGACION.md): las ideas adoptadas y las descartadas.
- Especificaciones: [por unidades](docs/UNIDADES.md) y [compacto](docs/FORMATO.md).

## Licencia

Todavía no hay una licencia elegida para este código. Incluye zlib 1.2.12, con la suya, en [codec/zlib/](codec/zlib). Las obras del examen no se redistribuyen: [datos/manifiesto.csv](datos/manifiesto.csv) indica de dónde bajarlas y bajo qué licencia.

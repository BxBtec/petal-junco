# Junco

Junco es un formato de audio **sin pérdida**: guarda la música en un archivo más chico y al leerlo devuelve exactamente las mismas muestras, como FLAC. Este repositorio trae el programa de terminal, una biblioteca en C y un reproductor para macOS. Los archivos llevan la extensión `.petal`.

## Resultado

Medido una sola vez sobre 36 obras que no se habían usado para desarrollar, en una Mac con Apple M5 Max y con un solo hilo, contra FLAC en su nivel más alto (`-8`):

| Junco normal contra FLAC -8 | |
|---|---:|
| Tamaño de los archivos | **5,9 % menos** |
| Tiempo al comprimir | **0,42** del de FLAC |
| Tiempo al leer | **0,44** del de FLAC |

Tres salvedades que cambian cómo se leen esos números:

- El 5,9 % deja afuera cuatro obras muy repetitivas, donde Junco gana entre 27 y 59 %. Con ellas el total da 12,9 %. La obra del medio ahorra 7,8 %, la que menos 0,3 %, y ninguna creció.
- FLAC calcula además una huella MD5 del audio. Sin ese cálculo, Junco tarda 0,48 al comprimir y 0,66 al leer.
- Los tiempos son del examen del laboratorio, no de este empaquetado. El programa examinado no es exactamente éste; las diferencias están en [Límites](#límites).

## La frontera: tamaño contra tiempo

Comprimir más suele costar más tiempo. Por eso no alcanza con preguntar cuál es el archivo más chico: hay que mirar las dos cosas juntas. Un compresor está en la **frontera de Pareto** cuando ningún otro le gana en una sin perder en la otra. Los que quedan por encima de la línea tienen siempre una alternativa que es más chica y más rápida a la vez.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/graficos/frontera-comprimir-oscuro.svg">
  <img src="docs/graficos/frontera-comprimir-claro.svg" alt="Tamaño contra tiempo al comprimir, 33 compresores. En el borde de abajo a la izquierda están Junco 1, Junco normal, Junco fuerte y Arco 1.">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/graficos/frontera-leer-oscuro.svg">
  <img src="docs/graficos/frontera-leer-claro.svg" alt="Tamaño contra tiempo al leer, 33 compresores. Los tres Junco empatan en tiempo y Arco 1 es más chico y más lento.">
</picture>

Son 33 configuraciones: cuatro de este proyecto y 29 ajenas. Los gráficos usan las 32 obras sin las cuatro repetitivas, que es la vista menos favorable a Junco. La frontera queda formada por las cuatro propias también con las 36 obras.

| | Tamaño, % del WAV | Comprimir 1 hora | Leer 1 hora |
|---|---:|---:|---:|
| Junco 1 | 52,74 % | 2,2 s | 1,2 s |
| **Junco normal** | **52,40 %** | **3,0 s** | **1,2 s** |
| Junco fuerte | 52,21 % | 5,4 s | 1,2 s |
| Arco 1 | 51,53 % | 25,1 s | 2,5 s |
| OptimFROG 10 | 52,78 % | 227,1 s | 136,1 s |
| FLAC -8 | 55,70 % | 7,0 s | 2,8 s |
| FLAC -5 | 56,23 % | 3,2 s | 2,8 s |
| TTA | 59,14 % | 2,9 s | 2,1 s |

De los ajenos, solo TTA comprime antes que Junco normal, y por 1 o 2 %. Ninguno lee antes. OptimFROG 10 da archivos más chicos que Junco normal en 22 de las 36 obras, pero en total ocupa más y tarda 77 veces lo que Junco normal al comprimir.

**La frontera es entre los compresores medidos.** Falta la velocidad de HALAC actual y de TAK oficial, que podrían cambiarla. La tabla completa está en [docs/MEDICIONES.md](docs/MEDICIONES.md).

## Cómo se llegó

### 1. Una base que ya estaba en el borde: Junco 1

Diecinueve generaciones de pruebas terminaron en Junco 1. Las primeras apostaban a osciladores y redes neuronales; casi todo el ahorro venía de otro lado. Junco 1 se quedó con lo que rendía: adivinar cada muestra a partir de las anteriores, separar graves y agudos, buscar pasajes que ya sonaron y escribir los errores con un codificador muy rápido. En 31 obras reservadas ocupó 8,64 % menos que FLAC -8.

### 2. El margen estaba en decidir mejor

Un desarme de los archivos mostró que el 99,6 % eran errores de predicción, y que un codificador perfecto para esos errores ahorraría como mucho 0,51 %. El camino era predecir mejor sin que el lector trabajara más. Por eso **no se tocó el formato**: se mejoró solo el programa que comprime. Los archivos nuevos los abre el mismo lector de Junco 1.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/graficos/camino-oscuro.svg">
  <img src="docs/graficos/camino-claro.svg" alt="Camino desde Junco 1 hasta Junco normal en cuatro pasos, y de ahí a Junco fuerte en dos más.">
</picture>

| Se agrega | Qué hace | Ahorro acumulado | Comprimir |
|---|---|---:|---:|
| Junco 1 | Punto de partida | 0 | 1,00 |
| Cuentas previas más rápidas | Los mismos archivos con menos trabajo | 0,001 % | 0,91 |
| Árbol de mitades | Parte cada bloque en mitades mientras convenga y ajusta un predictor a cada parte | 0,253 % | 1,05 |
| Órdenes elegidos en conjunto | Decide a la vez el largo del predictor de los dos canales, cobrando lo que le cuesta al lector | 0,393 % | 1,23 |
| Cortes óptimos → **normal** | Busca la mejor forma de repartir los errores en tramos | 0,521 % | 1,35 |
| Segunda pasada | Vuelve a ajustar con el error ya conocido | 0,595 % | 1,93 |
| Más búsqueda de pasajes → **fuerte** | Prueba más repeticiones | 0,740 % | 2,25 |

Son las 67 obras de desarrollo, las mismas con las que se eligió; los pasos intermedios se midieron una sola vez. En todos los pasos, leer costó entre 0,97 y 1,00 de Junco 1. El número que vale es el de las obras nuevas: **0,668 %** para normal y **1,079 %** para fuerte, contra Junco 1.

### 3. Que valga en cualquier máquina

Un programa rápido solo en esta Mac no alcanzaba. Se reescribieron las partes lentas cuando no hay **SIMD** (instrucciones que procesan varios números a la vez), se logró que el archivo salga idéntico en las tres variantes del programa y se bajó la memoria al comprimir de 811 a 26 MiB en la peor obra.

### 4. Un examen con reglas escritas antes

Se fijaron ocho requisitos, se bajaron 36 obras de 36 artistas y se midió una sola vez. **Normal pasó los ocho. Fuerte no pasó uno:** leyó a 1,0046 veces Junco 1 y el máximo era 1,00. La diferencia es un empate estadístico, pero la regla estaba escrita.

Por eso el perfil predeterminado es **normal**. Las alternativas:

- **Fuerte** ocupa 0,4 % menos que normal y tarda 1,8 veces lo que normal en comprimir. Viene en este programa.
- **Arco 1** ocupa 1,7 % menos que normal, tarda 8,5 veces lo que normal en comprimir y el doble en leer. Quedó en el laboratorio; no es un perfil de este programa.

### Lo que se probó y quedó afuera

| Idea | Qué dio |
|---|---|
| Red neuronal grande como predictor | 1,71 % en el mejor caso, sin contar el tiempo; el mínimo para seguir era 3 % |
| Predicción de contexto con JEPA (una forma de entrenar redes) | Entre −0,002 y +0,022 % |
| Filtro que se ajusta en cada muestra | Hasta 0,28 %, demasiado lento al leer |
| Leer con números de 16 bits | 11 % más rápido en la Mac, más lento sin SIMD |
| Formato nuevo con todo junto (versión E) | 0,96 % menos, pero comprimía más lento que FLAC -8 |
| Autosimilitud (fractales) | No ahorró bytes; la recursión sí, y es el árbol de mitades |
| Buscar 1 % más sobre fuerte | El techo fue 0,87 % leyendo a más del doble |

La lista completa, con motivo y carpeta de cada una, está en [docs/INVESTIGACION.md](docs/INVESTIGACION.md).

## Uso

### Terminal

Hace falta un compilador de C++20 y `make`. No hay otras dependencias.

```sh
make                                              # deja construido/junco

construido/junco tema.wav tema.petal              # comprime con el perfil normal
construido/junco fuerte tema.wav tema.petal       # un poco más chico, más lento
construido/junco leer tema.petal vuelta.wav       # recupera el audio
construido/junco info tema.petal                  # formato, tamaño y etiquetas
construido/junco comprobar tema.petal             # lee todo y verifica la integridad

construido/junco etiquetar tema.petal TITLE="Título" ARTIST="Artista" COVER=@tapa.jpg
construido/junco etiquetar tema.petal             # quita las etiquetas
```

El archivo de destino no puede existir. `junco normal`, `junco fuerte` y `junco leer` aceptan al final la cantidad de hilos, de 1 a 32; el archivo sale igual con cualquiera.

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
- **Lista de reproducción** con búsqueda, azar, repetición y M3U. Pasa de una obra a otra sin huecos cuando comparten frecuencia. También reproduce FLAC, WAV, AIFF, ALAC, AAC y MP3.
- **Conversor por lotes** de WAV, FLAC, AIFF y ALAC a `.petal`. Conserva etiquetas y tapa, compara el resultado con el original muestra por muestra y nunca borra ni pisa archivos.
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

También se puede abrir un `.petal`, saltar a cualquier punto y leer por partes sin descomprimirlo entero. Un mismo lector no se usa desde dos hilos a la vez.

## Qué hay en el repositorio

| Carpeta | Contenido |
|---|---|
| [codec/](codec) | Compresor, lector, biblioteca y programa de terminal |
| [app/](app) | Reproductor y conversor para macOS |
| [docs/](docs) | Explicación, mediciones, investigación y gráficos |
| [datos/](datos) | Resultados del examen en CSV: bytes y tiempos por obra, y las 36 obras con su licencia |
| [herramientas/](herramientas) | `graficos.py` rehace los gráficos y las tablas; `lector_referencia.py` es un lector independiente |
| [pruebas/](pruebas) | Pruebas del códec, archivos dañados y huellas de referencia |

`make graficos` rehace los gráficos desde `datos/` con Python 3, sin instalar nada.

## Pruebas

```sh
make probar         # ida y vuelta, biblioteca, programa y archivos dañados
make probar-app     # el reproductor, en silencio (abre la ventana)
make probar-rutas   # sin SIMD y con cada nivel de x86; tarda unos cinco minutos
make fuzz           # daño al azar durante SEGUNDOS=900
```

En una corrida de 16 minutos se leyeron 348.566 archivos dañados a propósito y ninguno rompió ni colgó a los lectores. En 104 de ellos el programa aceptó el archivo y la biblioteca lo rechazó; no pasó con ningún archivo escrito por Junco. Hay una configuración de integración continua para GitHub que todavía no se ejecutó allí.

## Límites

- **Solo estéreo** de 16 o 24 bits, entre 8 y 384 kHz. Mono y multicanal no están.
- **No se probó en una PC real.** La variante x86 se midió en la Mac con Rosetta, el traductor de Apple, así que sus tiempos son orientativos. Windows y Linux no se probaron.
- **El programa examinado es anterior a éste.** Después se cambió para que el archivo sea igual en toda máquina y para usar menos memoria. En las 67 obras de desarrollo ese programa final comprimió a 0,49 de FLAC -8, con bytes que difieren en 0,001 %. De este repositorio se comprobó, en cinco obras, que escribe los mismos bytes que aquel, con tiempos parecidos.
- **Al comprimir usa más memoria que FLAC:** hasta 28 MiB en normal contra unos 2 a 4.
- **Lo nuevo de este repositorio no pasó por el examen:** las etiquetas, los WAV «extensibles» de 24 bits y la biblioteca C. Un archivo sin etiquetas es idéntico al de siempre. Uno con etiquetas no lo abren los lectores viejos.
- **Es un formato joven,** con pocos programas que lo abran. Conviene conservar los originales.
- El examen es de música con licencia libre publicada en internet. Otra colección puede dar otro ahorro.

## Para seguir leyendo

- [Cómo funciona](docs/COMO-FUNCIONA.md): el algoritmo, paso a paso y sin suponer conocimientos previos.
- [Mediciones](docs/MEDICIONES.md): protocolo, los 33 compresores, requisitos, memoria e incertidumbre.
- [Investigación](docs/INVESTIGACION.md): todas las ideas, adoptadas y descartadas.
- [Formato](docs/FORMATO.md): especificación del archivo `.petal`.

## Licencia

Todavía no hay una licencia elegida para este código. Incluye zlib 1.2.12, con la suya, en [codec/zlib/](codec/zlib). Las obras del examen no se redistribuyen: [datos/manifiesto.csv](datos/manifiesto.csv) indica de dónde bajarlas y bajo qué licencia.

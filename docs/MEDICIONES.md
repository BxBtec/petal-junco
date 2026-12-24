# Mediciones

Todo lo que se midió para comparar Junco con otros compresores, con sus condiciones y sus huecos. Los datos están en [datos/](../datos) y las tablas de compresores se rehacen con `python3 herramientas/graficos.py tablas`.

Hay dos conjuntos de obras y no se mezclan:

- **El examen:** 36 obras nuevas, medidas una sola vez. De ahí salen los números que se citan.
- **Las obras de desarrollo:** 67, usadas para elegir. Favorecen a Junco, porque se lo ajustó con ellas. Sirven para comparar versiones propias.

Las rutas que empiezan con `AudioCompression/` son del laboratorio donde se hizo la investigación. No forman parte de este repositorio.

## Términos

- **ns por par:** nanosegundos de procesador por cada par de muestras, una izquierda y una derecha. Multiplicado por 0,159 da los segundos para una hora de música a 44,1 kHz.
- **Tiempo de procesador:** lo que trabajó el procesador, sin contar esperas. Con un hilo es casi igual al del reloj.
- **Cociente:** el tiempo de uno dividido por el del otro. 0,42 quiere decir que tarda el 42 %.
- **Intervalo de 95 %:** se sortean 36 obras de las 36, con repetición, 10.000 veces, y se mira entre qué valores cae el resultado. Muestra cuánto depende de las obras que tocaron.

## Protocolo del examen

Se escribió antes de comprimir o medir ninguna de las 36 obras (`AudioCompression/28_confirmacion/PROTOCOLO.md`).

- **Obras:** 36 de 36 artistas, nueve géneros, 18 de 16 bits y 18 de 24; 29 a 44,1 kHz y 7 a 48. Son 152 minutos y 2,1 GB de WAV. Se sortearon de la colección `netlabels` de archive.org, todas con licencia Creative Commons o de dominio público. La lista está en [manifiesto.csv](../datos/manifiesto.csv).
- **Una pasada.** Nada se eligió ni se cambió después, y no se descartó ninguna obra. La regla del sorteo se ajustó tres veces durante la descarga para no repetir artista, antes de medir.
- **Tiempos:** un hilo, siete rondas en orden al azar. En cada ronda se suma el tiempo de las 36 obras y se divide por el del rival; vale la mediana de las siete. También se sorteó el tamaño del entorno del proceso, que puede alterar los tiempos.
- **Exactitud:** cada archivo se leyó con seis lectores y se comparó muestra por muestra con el original.
- **Máquina:** Apple M5 Max de 18 núcleos, macOS 26.6.2.
- **FLAC:** versión 1.5.0, con `-8 -j1 --no-padding --no-seektable`.

## Requisitos y resultado

| | Requisito | Normal | Fuerte |
|---|---|---:|---:|
| C1 | Audio idéntico | sí, 216 lecturas | sí, 216 lecturas |
| C2 | Ahorro contra Junco 1; el extremo bajo del intervalo debe superar 0,25 % (normal) o 0,40 % (fuerte) | 0,668 % [0,482 a 0,871] | 1,079 % [0,780 a 1,398] |
| C3 | Ahorro positivo en 16 y en 24 bits | 0,742 y 0,628 % | 1,221 y 1,003 % |
| C4 | Leer: hasta 1,00 de Junco 1 | 0,9971 [0,9858 a 1,0001] | **1,0046** [0,9954 a 1,0094] |
| C5 | Comprimir: hasta 1,50 de Junco 1 | 1,319 | no aplica (2,441) |
| C6 | Comprimir: hasta 1,00 de FLAC -8 | 0,419 | 0,775 |
| C7 | Comprimir, peor obra: hasta 1,20 de FLAC -8 | 0,654 | 1,140 |
| C8 | Leer sin SIMD: hasta 1,00 de FLAC -8 | 0,841 | 0,847 |
| | **Veredicto** | **pasa los ocho** | **no pasa C4** |

En C2 los corchetes son el intervalo de 95 %; en C4, el mínimo y el máximo de las siete rondas.

C4 es un empate en los dos perfiles. Al sortear obras, el cociente va de 0,983 a 1,013 en normal y de 0,989 a 1,020 en fuerte. No corresponde decir que normal lee más rápido que Junco 1 ni que fuerte lee más lento.

## Contra FLAC -8

| | Normal | Fuerte | Junco 1 |
|---|---:|---:|---:|
| Ahorro, 32 obras sin las repetitivas | **5,918 %** | 6,267 % | 5,307 % |
| Ahorro, 36 obras | 12,864 % [6,49 a 20,44] | 13,224 % [6,87 a 20,78] | 12,278 % |
| Ahorro, mediana de las 36 obras | 7,775 % | 8,017 % | 6,838 % |
| Comprimir | 0,419 | 0,775 | 0,318 |
| Comprimir, FLAC sin MD5 | 0,484 | 0,896 | |
| Leer | 0,436 | 0,440 | 0,437 |
| Leer, FLAC sin MD5 | 0,662 | 0,668 | 0,663 |

FLAC calcula una huella MD5 del audio al comprimir y la comprueba al leer. Junco usa un control más liviano. Por eso están las dos comparaciones.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="graficos/por-obra-oscuro.svg">
  <img src="graficos/por-obra-claro.svg" alt="Ahorro de Junco normal contra FLAC -8 en cada una de las 36 obras, de 59,3 a 0,3 %.">
</picture>

Las cuatro obras repetitivas son `g21_24_experimental_2`, `g21_24_clasica_2`, `g21_24_electronica_2` y `g21_16_hiphop_1`. Separarlas se decidió después de ver los resultados, al notar que inflaban el total. Por eso se informan las dos cifras y se usa la menor como titular.

## Los 33 compresores

Tamaño en porcentaje del WAV; tiempos en ns por par. La primera mitad de la tabla usa las 32 obras sin las repetitivas y la segunda, las 36. En negrita, los propios. Las opciones exactas están en [compresores.csv](../datos/compresores.csv).

| Compresor | Tamaño sin las 4 | Comprimir | Leer | Tamaño, 36 obras | Comprimir | Leer | Rondas |
|---|---:|---:|---:|---:|---:|---:|---:|
| **Arco 1** | 51,53 % | 158,2 | 15,5 | 47,28 % | 155,0 | 15,6 | 1 |
| **Junco fuerte** | 52,21 % | 34,0 | 7,7 | 48,04 % | 34,9 | 7,9 | 7 |
| **Junco normal** | 52,40 % | 18,6 | 7,7 | 48,24 % | 18,9 | 7,8 | 7 |
| **Junco 1** | 52,74 % | 13,9 | 7,7 | 48,56 % | 14,3 | 7,8 | 7 |
| OptimFROG 10 | 52,78 % | 1.430,2 | 857,6 | 52,38 % | 1.430,8 | 857,3 | 1 |
| OptimFROG 6 | 53,42 % | 389,0 | 262,6 | 53,00 % | 389,1 | 262,2 | 1 |
| TAK-X 2 | 53,76 % | 4.626,2 | 52,9 | 53,41 % | 4.607,3 | 52,9 | 1 |
| Tola archive | 53,91 % | 965,7 | 969,7 | 53,57 % | 966,5 | 970,3 | 1 |
| Tola | 54,17 % | 42,7 | 49,7 | 53,85 % | 42,8 | 49,5 | 7 |
| OptimFROG 2 | 54,35 % | 155,4 | 112,0 | 53,91 % | 156,0 | 111,9 | 1 |
| Tola rápida | 54,48 % | 29,2 | 39,1 | 54,14 % | 29,4 | 38,9 | 7 |
| TAK 0 (TAKX) | 54,55 % | 2.883,5 | 23,0 | 54,29 % | 2.886,1 | 23,2 | 1 |
| MPEG-4 ALS b | 54,55 % | 554,5 | 88,5 | 54,15 % | 554,5 | 88,7 | 1 |
| WavPack -hhx6 | 55,00 % | 4.679,5 | 71,6 | 54,71 % | 4.708,8 | 71,0 | 1 |
| MPEG-4 ALS z3 | 55,00 % | 941,5 | 921,1 | 54,49 % | 942,8 | 922,3 | 1 |
| flaco -10 | 55,21 % | 468,3 | 16,7 | 54,84 % | 457,8 | 17,3 | 1 |
| FLAC -8 | 55,70 % | 44,1 | 17,5 | 55,36 % | 45,0 | 17,8 | 7 |
| flaco -8 | 55,72 % | 31,7 | 13,9 | 55,40 % | 31,7 | 14,2 | 7 |
| FLAC -5 | 56,23 % | 20,4 | 17,4 | 55,91 % | 20,6 | 17,7 | 7 |
| Monkey's 4000 | 56,64 % | 73,6 | 78,5 | 56,04 % | 73,7 | 78,7 | 7 |
| Monkey's 5000 | 57,06 % | 266,6 | 245,2 | 56,39 % | 267,2 | 246,3 | 1 |
| Monkey's 3000 | 57,09 % | 41,6 | 48,7 | 56,54 % | 41,6 | 48,9 | 7 |
| SRLA 6 | 57,19 % | 971,4 | 24,8 | 56,77 % | 966,9 | 24,7 | 1 |
| Monkey's 2000 | 57,43 % | 38,5 | 44,6 | 56,85 % | 38,5 | 44,7 | 7 |
| SRLA 4 | 57,68 % | 60,3 | 22,1 | 57,22 % | 60,2 | 22,1 | 7 |
| WavPack -hh | 57,89 % | 71,7 | 72,2 | 57,49 % | 71,4 | 71,5 | 7 |
| WavPack | 58,55 % | 37,4 | 42,3 | 58,19 % | 37,5 | 42,3 | 7 |
| Monkey's 1000 | 58,87 % | 29,6 | 34,9 | 58,33 % | 29,6 | 35,1 | 7 |
| TTA | 59,14 % | 18,4 | 13,1 | 58,49 % | 18,5 | 13,2 | 7 |
| WavPack -f | 60,97 % | 27,9 | 32,7 | 60,38 % | 28,0 | 32,9 | 7 |
| Dana 0 | 61,18 % | 111,2 | 76,5 | 60,84 % | 111,8 | 76,7 | 1 |
| TAK-X 0 | 61,72 % | 124,5 | 28,7 | 61,30 % | 124,8 | 29,1 | 1 |
| ALAC (FFmpeg) | 61,89 % | 55,0 | 47,1 | 61,45 % | 55,1 | 47,3 | 7 |

**La columna «Rondas» importa.** Los que dicen 1 son lentos: se midieron una vez y con tres procesos a la vez, así que su tiempo es aproximado. Entre ellos está Arco 1. OptimFROG solo existe para Mac con procesador Intel y corrió con Rosetta, lo que lo hace más lento de lo que sería.

### La frontera

Un compresor está en la frontera si ningún otro es a la vez igual o más chico e igual o más rápido, y mejor en al menos una de las dos cosas.

| | 36 obras | Sin las 4 | Solo 16 bits | Solo 24 bits |
|---|---|---|---|---|
| Al comprimir | los cuatro propios | los cuatro | los cuatro | los cuatro |
| Al leer | los cuatro propios | los cuatro | Arco 1, fuerte y normal | los cuatro |

Al leer, los tres Junco están a menos de 1 % entre sí: que cada uno figure o no en la frontera depende del ruido. Lo firme es que ningún ajeno medido entra. El más cercano al leer es TTA, que tarda 1,7 veces lo que normal.

### Dónde ganan otros

- OptimFROG 10 da un archivo más chico que Junco normal en 22 de las 36 obras. En 20 es además el más chico de todos los ajenos; Junco normal les gana a todos en 14.
- En las obras de 16 bits, sin la repetitiva, OptimFROG 10 ocupa 1,2 % menos que normal en total. Con las 36 obras, tarda unas 76 veces lo de normal al comprimir y 110 al leer.
- TTA comprime en 0,99 del tiempo de normal, con archivos 12,9 % más grandes, en las 32 obras sin las repetitivas. Con las 36, en 0,98.

## Con y sin SIMD

SIMD son las instrucciones que procesan varios números a la vez. Hay tres variantes del programa: **NEON** (la de los procesadores ARM, como esta Mac), **SSE2** (la de cualquier PC de 64 bits) y **escalar** (sin SIMD). Cada una se compara con FLAC -8 compilado igual. SSE2 se midió con Rosetta, así que es orientativo.

### Programa final

Es el del laboratorio (`AudioCompression/35_junco_universal`), del que sale el código de este repositorio. Obras de desarrollo, siete rondas ([programa_final.csv](../datos/programa_final.csv)).

| Cociente contra FLAC -8 al comprimir | NEON | Escalar | SSE2 |
|---|---:|---:|---:|
| Normal | 0,491 | 0,485 | 0,546 |
| Normal, peor obra | 0,81 | 0,71 | 0,91 |
| Fuerte | 0,911 | 0,865 | 0,933 |
| Fuerte, peor obra | 1,93 | 1,66 | 1,88 |

| ns por par, normal | NEON | Escalar | SSE2 |
|---|---:|---:|---:|
| Comprimir | 20,5 | 43,9 | 40,8 |
| Leer | 7,4 | 13,7 | 18,0 |

Normal pasó sus ocho requisitos. Fuerte falló uno: entre 16 y 19 obras de las 67 tardaron más de 1,20 veces lo de FLAC -8.

Las tres variantes escribieron el mismo archivo en las 67 obras, y las 1.072 lecturas de normal dieron el audio exacto.

### Programa del examen

El programa examinado era anterior y **sin SIMD comprimía más lento que FLAC -8**. La falla se conocía de antemano y se arregló después.

| Cociente contra FLAC -8 | Obras | Rondas | Normal | Fuerte |
|---|---:|---:|---:|---:|
| Comprimir, escalar | 8 | 7 | **1,186** | **2,440** |
| Comprimir, SSE2 | 8 | 3 | 0,811 | 1,188 |
| Leer, escalar | 36 | 7 | 0,841 | 0,847 |
| Leer, SSE2 | 36 | 3 | 0,761 | 0,766 |

### Ocho hilos

Ocho obras, tiempo de reloj, contra Junco 1 con ocho hilos. No decidía nada.

| | Normal | Fuerte | FLAC -8 |
|---|---:|---:|---:|
| Comprimir | 1,18 | 2,29 | 1,72 |
| Leer | 1,04 | 1,03 | 9,16 |

FLAC no reparte la lectura entre hilos.

## Memoria

Máximo de memoria al comprimir, un hilo, 67 obras de desarrollo ([memoria_final.csv](../datos/memoria_final.csv)). En MiB: obra mediana y peor obra.

| | NEON | Escalar | SSE2 |
|---|---:|---:|---:|
| Normal, antes | 96,9 y 811,2 | 96,7 y 811,1 | 100,4 y 815,3 |
| **Normal, final** | **17,5 y 25,8** | 17,4 y 25,6 | 21,3 y 28,3 |
| Fuerte, final | 22,2 y 46,8 | 22,0 y 46,6 | 26,7 y 56,1 |
| FLAC -8 | 2,3 y 2,4 | 2,3 y 2,3 | 4,2 y 4,2 |

Una obra de 180 minutos usa 20,9 MiB con normal. Usar menos memoria cuesta entre 5 y 10 % más de tiempo.

En el examen, con el programa anterior y cuatro obras, normal usó entre 185 y 239 MiB al comprimir y entre 8 y 45 al leer ([memoria_examen.csv](../datos/memoria_examen.csv)). Al leer, algunas obras con pasajes repetidos llegan a 72.

## Solo tamaño: HALAC, TAK oficial y LA

Son programas para Windows. Se los corrió emulados, así que el tamaño vale y la velocidad no. Las obras son de desarrollo, lo que favorece a Junco.

| | Obras | Ocupa, contra Junco normal | Junco normal más chico en |
|---|---:|---:|---:|
| HALAC 1.11.0, nivel 8 | 67 | 2,9 % más | 36 de 67 |
| — solo 24 bits | 29 | 0,4 % más | 13 de 29 |
| TAK 2.3.3, `-p4m` | 61 | 4,1 % más | 59 de 61 |
| LA 0.4, `-high` | 21, todas de 16 bits | 7,0 % más | 11 de 21 |

En 24 bits, HALAC gana en más obras que Junco. Es la comparación que más podría cambiar la frontera, porque es un programa pensado para ser rápido.

Fuente: `AudioCompression/23_g19/resultados/pc/`, contra los archivos de `AudioCompression/35_junco_universal/resultados/bytes.csv`.

## Lo que falta

- **Una PC real,** con Windows o Linux.
- **La velocidad de HALAC, TAK oficial y LA.** TAK está en la tabla con TAKX, otra implementación, que no representa la velocidad del original.
- OptimFROG sin emular.
- Los niveles más lentos de TAKX y Dana. TAKX 2 en formato TAK y Sac se corrieron solo en ocho obras, como referencia y fuera de la frontera.
- Shorten y MPEG-4 SLS.
- FLAC -5 sin MD5, que probablemente comprima más rápido que Junco normal.
- **Repetir los tiempos con este repositorio.** Se comprobó que en cinco obras escribe los mismos bytes que el programa final del laboratorio, con tiempos parecidos. El examen completo no se repitió.

## Cuánto confiar

- **El ahorro contra Junco 1 es firme en signo y chico en tamaño.** Ninguna obra creció. Sin las cinco que más ganan, normal queda en 0,574 %. Hay dos obras cuya procedencia es dudosa (`g21_24_folk_2` y `g21_24_rock_2`); sin ellas da 0,650 %.
- **El ahorro contra FLAC depende mucho de la música.** El intervalo con las 36 obras va de 6,5 a 20,4 %.
- **Los tiempos contra FLAC son estables en esta máquina:** entre rondas, el cociente al comprimir fue de 0,418 a 0,420. En otra máquina pueden cambiar.
- **Las 36 obras ya están gastadas.** Si se ajusta algo mirando sus resultados, hacen falta obras nuevas para volver a confirmar.

## Archivos de datos

| Archivo | Contenido |
|---|---|
| [frontera.csv](../datos/frontera.csv) | Tamaño y tiempos de los 33, con las 36 obras |
| [compresores.csv](../datos/compresores.csv) | Nombre, versión y opciones |
| [bytes_por_obra.csv](../datos/bytes_por_obra.csv) | Bytes de cada obra con cada compresor |
| [tiempos_por_obra.csv](../datos/tiempos_por_obra.csv) | Tiempo de procesador de cada obra y ronda, en ns |
| [tiempos_rutas.csv](../datos/tiempos_rutas.csv) | Lo mismo para NEON, escalar y SSE2, y para FLAC sin MD5 |
| [memoria_examen.csv](../datos/memoria_examen.csv), [memoria_final.csv](../datos/memoria_final.csv) | Memoria máxima |
| [programa_final.csv](../datos/programa_final.csv) | Tiempos del programa final |
| [camino.csv](../datos/camino.csv), [aportes.csv](../datos/aportes.csv) | Qué aportó cada pieza |
| [manifiesto.csv](../datos/manifiesto.csv) | Las 36 obras: título, artista, licencia, origen y huella del archivo original |

`graficos.py` recalcula la frontera desde los bytes y los tiempos por obra, y se detiene si no coincide con `frontera.csv`.

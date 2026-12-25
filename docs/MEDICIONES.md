# Mediciones

Todo lo que se midió para comparar Junco con otros compresores, con sus condiciones y sus huecos. Los datos están en [datos/](../datos) y las tablas se rehacen con `python3 herramientas/graficos.py tablas`.

- [Parte 1](#parte-1-junco-por-unidades): Junco por unidades contra FLAC.
- [Parte 2](#parte-2-junco-compacto-y-los-33-compresores): Junco compacto contra otros 32 compresores.

Hay tres conjuntos de obras y no se mezclan:

- **Desarrollo:** 67 obras, usadas para elegir. Favorecen a Junco, porque se lo ajustó con ellas.
- **Confirmación:** 45 obras que no se usaron para elegir nada del formato por unidades. Antes habían servido para confirmar otra variante de Junco.
- **El examen:** 36 obras nuevas, medidas una sola vez con el formato compacto.

Las rutas que empiezan con `AudioCompression/` son del laboratorio donde se hizo la investigación. No forman parte de este repositorio.

## Términos

- **Instrucciones y ciclos por par:** cuánto trabaja el procesador por cada par de muestras, una izquierda y una derecha. Las instrucciones casi no varían entre corridas; los ciclos se parecen más al tiempo.
- **ns por par:** nanosegundos de procesador por par. Multiplicado por 0,159 da los segundos para una hora de música a 44,1 kHz.
- **Cociente:** lo de uno dividido por lo del otro. 0,42 quiere decir que cuesta el 42 %.
- **SIMD:** instrucciones que procesan varios números a la vez. NEON es la de los procesadores ARM, como esta Mac.
- **Intervalo de 95 %:** se sortean las obras con repetición 10.000 veces y se mira entre qué valores cae el resultado. Muestra cuánto depende de las obras que tocaron.

# Parte 1. Junco por unidades

## La confirmación

Regla escrita antes de medir, el 25 de diciembre de 2026: pasa si en las 45 obras el audio vuelve exacto y Junco normal gana en tamaño, instrucciones y memoria, al comprimir y al leer. Rival: `flac -8` 1.5.0, sin MD5, relleno ni tabla de saltos. Un hilo, NEON, Apple M5 Max. **Pasó.**

| Junco / FLAC -8 | Promedio | Peor obra | Obras perdidas |
|---|---:|---:|---:|
| Tamaño | 0,979 | 0,999 | 0 |
| Instrucciones al comprimir | 0,435 | 0,515 | 0 |
| Ciclos al comprimir | 0,403 | 0,495 | 0 |
| Memoria al comprimir | 0,828 | 0,846 | 0 |
| Instrucciones al leer | 0,675 | 0,790 | 0 |
| Ciclos al leer | 0,642 | 0,755 | 0 |
| Memoria al leer | 0,810 | 0,820 | 0 |

Sumadas, las 45 ocupan 1,68 % menos que en FLAC. Obra por obra: [confirmacion_unidades.csv](../datos/confirmacion_unidades.csv). La peor en tamaño gana por una milésima: el signo es firme en estas obras, pero no garantiza otras.

## La frontera contra los nueve niveles de FLAC

67 obras de desarrollo, un hilo, FLAC sin MD5 ([unidades_desarrollo.csv](../datos/unidades_desarrollo.csv)).

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="graficos/frontera-unidades-oscuro.svg">
  <img src="graficos/frontera-unidades-claro.svg" alt="Tamaño contra instrucciones al comprimir. Los cinco perfiles de Junco quedan abajo y a la izquierda de los nueve niveles de FLAC.">
</picture>

| | Tamaño contra FLAC -8 | Instrucciones por par | Ciclos por par | Instrucciones, sin SIMD | Ciclos, sin SIMD |
|---|---:|---:|---:|---:|---:|
| **mínimo** | +2,60 % | 100 | 30 | 190 | 60 |
| **rápido** | +0,17 % | 114 | 34 | 205 | 64 |
| **medio** | −1,25 % | 159 | 45 | 292 | 92 |
| **normal** | −1,88 % | 329 | 85 | 561 | 167 |
| **fuerte** | −2,03 % | 500 | 130 | 998 | 270 |
| FLAC -0 | +10,22 % | 168 | 57 | 229 | 71 |
| FLAC -1 | +7,61 % | 178 | 59 | 256 | 78 |
| FLAC -2 | +7,23 % | 201 | 63 | 332 | 97 |
| FLAC -3 | +4,71 % | 193 | 60 | 322 | 93 |
| FLAC -4 | +1,48 % | 209 | 63 | 375 | 107 |
| FLAC -5 | +1,05 % | 283 | 82 | 590 | 163 |
| FLAC -6 | +0,73 % | 424 | 118 | 991 | 268 |
| FLAC -7 | +0,10 % | 474 | 132 | 1.128 | 317 |
| FLAC -8 | 0 | 786 | 209 | 2.114 | 598 |

| Obras, de 67, con algún perfil más chico y con menos trabajo | -0 | -1 | -2 | -3 | -4 | -5 | -6 | -7 | -8 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Instrucciones | 67 | 67 | 67 | 67 | 67 | 67 | 67 | 67 | 67 |
| Ciclos | 67 | 67 | 67 | 67 | 67 | 67 | 67 | 67 | 67 |
| Instrucciones, sin SIMD | 67 | 67 | 67 | 67 | 67 | 67 | 67 | 67 | 67 |
| Ciclos, sin SIMD | 67 | 67 | 67 | 67 | 67 | 67 | 67 | 67 | 67 |

«Sin SIMD» compara los dos programas compilados sin instrucciones vectoriales, en la misma Mac.

**En x86 no se sostiene del todo.** Con 12 obras y Rosetta, el traductor de Apple, contra `-0`, `-1` y `-2` sólo entre 6 y 8 de las 12 tienen un perfil que gane en todo; desde `-3` ganan las 12. Es orientativo: no reemplaza a una PC.

## Leer

Junco normal contra `flac -d` sin MD5, 67 obras de desarrollo, programa del laboratorio.

| | Promedio | Peor obra |
|---|---:|---:|
| Instrucciones, NEON | 0,742 | 0,895 |
| Ciclos, NEON | 0,732 | 0,844 |
| Instrucciones, sin SIMD | 0,745 | 0,812 |
| Ciclos, sin SIMD | 0,896 | 0,981 |

## Abrir y saltar

| Bytes que hay que bajar, promedio | Junco por unidades | FLAC -8 | Obras en que gana Junco |
|---|---:|---:|---:|
| Empezar a sonar | 6.166 | 6.570 | 67 de 67 |
| Saltar a un punto | 17.420 | 23.760 | 67 de 67 |
| Peor salto de cada obra | 22.409 | 30.184 | 67 de 67 |

«Empezar a sonar» y «saltar» son los bytes que cubren 4.096 pares. En FLAC son los marcos enteros que tocan ese tramo. A los dos se les regala saber dónde está el punto. Se midió con el mismo formato y un compresor anterior ([unidades_acceso.csv](../datos/unidades_acceso.csv)).

Este repositorio todavía no tiene un índice en el archivo: el lector lo arma al abrir, recorriendo los largos de las unidades. En un disco es inmediato; por red haría falta agregar el índice.

Un byte dañado inutiliza una unidad de 2.048 pares; en FLAC, un marco de 4.096. Los lectores de este repositorio se detienen ahí y no siguen con el resto.

## El programa de este repositorio

Las cifras anteriores son del programa del laboratorio. El de acá le agrega biblioteca, etiquetas y los dos formatos. En seis obras de desarrollo y diez casos escribió **los mismos bytes**, con este costo:

| | Contra el del laboratorio | Memoria | Memoria de FLAC -8 |
|---|---:|---:|---:|
| Comprimir, instrucciones | 1,001 a 1,027 | 2,14 a 2,28 MiB | 2,33 a 2,36 MiB |
| Leer, instrucciones | 1,004 a 1,017 | 1,95 a 2,00 MiB | 2,00 a 2,03 MiB |

La ventaja en memoria al leer queda casi en un empate, porque el programa completo ocupa más que el lector suelto. El resto no cambia.

Sin SIMD, en ocho obras contra FLAC -8 sin MD5, este programa comprimió con 0,28 de las instrucciones y 0,29 de los ciclos, y leyó con 0,74 y 0,85. Ganó en las ocho.

## Contra el formato compacto

En las 67 obras, normal ocupa 5,35 % más que compacto; compacto ocupa 6,86 % menos que FLAC -8 y normal, 1,88 %. Por obra, la mediana es 1,8 % más y la peor, 75 %, una de música de bucles. En una sola obra gana normal.

## Dónde pierde

FLAC ocupa menos en silencio, valores constantes, ruido puro, algunos tonos sintéticos de 24 bits y clips muy cortos. La causa es la cabeza de 12 bytes de cada unidad. Son diferencias de pocos bytes por unidad.

# Parte 2. Junco compacto y los 33 compresores

En esta parte los perfiles se nombran como en el programa actual: `compacto` se llamaba «normal» cuando se hizo el examen, y `compacto-fuerte`, «fuerte».

## Protocolo del examen

Se escribió antes de comprimir o medir ninguna de las 36 obras (`AudioCompression/28_confirmacion/PROTOCOLO.md`).

- **Obras:** 36 de 36 artistas, nueve géneros, 18 de 16 bits y 18 de 24; 29 a 44,1 kHz y 7 a 48. Son 152 minutos y 2,1 GB de WAV. Se sortearon de la colección `netlabels` de archive.org, todas con licencia Creative Commons o de dominio público. La lista está en [manifiesto.csv](../datos/manifiesto.csv).
- **Una pasada.** Nada se eligió ni se cambió después, y no se descartó ninguna obra. La regla del sorteo se ajustó tres veces durante la descarga para no repetir artista, antes de medir.
- **Tiempos:** un hilo, siete rondas en orden al azar. En cada ronda se suma el tiempo de las 36 obras y se divide por el del rival; vale la mediana de las siete. También se sorteó el tamaño del entorno del proceso, que puede alterar los tiempos.
- **Exactitud:** cada archivo se leyó con seis lectores y se comparó muestra por muestra con el original.
- **Máquina:** Apple M5 Max de 18 núcleos, macOS 26.6.2.
- **FLAC:** versión 1.5.0, con `-8 -j1 --no-padding --no-seektable`.

## Requisitos y resultado

| | Requisito | Compacto | Compacto fuerte |
|---|---|---:|---:|
| C1 | Audio idéntico | sí, 216 lecturas | sí, 216 lecturas |
| C2 | Ahorro contra Junco 1; el extremo bajo del intervalo debe superar 0,25 % (compacto) o 0,40 % (compacto fuerte) | 0,668 % [0,482 a 0,871] | 1,079 % [0,780 a 1,398] |
| C3 | Ahorro positivo en 16 y en 24 bits | 0,742 y 0,628 % | 1,221 y 1,003 % |
| C4 | Leer: hasta 1,00 de Junco 1 | 0,9971 [0,9858 a 1,0001] | **1,0046** [0,9954 a 1,0094] |
| C5 | Comprimir: hasta 1,50 de Junco 1 | 1,319 | no aplica (2,441) |
| C6 | Comprimir: hasta 1,00 de FLAC -8 | 0,419 | 0,775 |
| C7 | Comprimir, peor obra: hasta 1,20 de FLAC -8 | 0,654 | 1,140 |
| C8 | Leer sin SIMD: hasta 1,00 de FLAC -8 | sin validez | sin validez |
| | **Veredicto** | **pasa C1 a C7** | **no pasa C4** |

**C8 se retiró el 25 de diciembre de 2026.** Había dado 0,841 y 0,847, pero la variante «sin SIMD» de Junco conservaba instrucciones vectoriales y la de FLAC no. La comparación favorecía a Junco ([detalle](#con-y-sin-simd)).

En C2 los corchetes son el intervalo de 95 %; en C4, el mínimo y el máximo de las siete rondas.

C4 es un empate en los dos perfiles. Al sortear obras, el cociente va de 0,983 a 1,013 en compacto y de 0,989 a 1,020 en compacto fuerte. No corresponde decir que uno lee más rápido que Junco 1 ni que el otro lee más lento.

## Contra FLAC -8

| | Compacto | Compacto fuerte | Junco 1 |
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
  <img src="graficos/por-obra-claro.svg" alt="Ahorro de Junco compacto contra FLAC -8 en cada una de las 36 obras, de 59,3 a 0,3 %.">
</picture>

Las cuatro obras repetitivas son `g21_24_experimental_2`, `g21_24_clasica_2`, `g21_24_electronica_2` y `g21_16_hiphop_1`. Separarlas se decidió después de ver los resultados, al notar que inflaban el total. Por eso se informan las dos cifras y se usa la menor como titular.

## Los 33 compresores

Tamaño en porcentaje del WAV; tiempos en ns por par. La primera mitad de la tabla usa las 32 obras sin las repetitivas y la segunda, las 36. En negrita, los propios. Las opciones exactas están en [compresores.csv](../datos/compresores.csv).

| Compresor | Tamaño sin las 4 | Comprimir | Leer | Tamaño, 36 obras | Comprimir | Leer | Rondas |
|---|---:|---:|---:|---:|---:|---:|---:|
| **Arco 1** | 51,53 % | 158,2 | 15,5 | 47,28 % | 155,0 | 15,6 | 1 |
| **Junco compacto fuerte** | 52,21 % | 34,0 | 7,7 | 48,04 % | 34,9 | 7,9 | 7 |
| **Junco compacto** | 52,40 % | 18,6 | 7,7 | 48,24 % | 18,9 | 7,8 | 7 |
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
| Al leer | los cuatro propios | los cuatro | Arco 1 y los dos compactos | los cuatro |

Al leer, los tres Junco están a menos de 1 % entre sí: que cada uno figure o no en la frontera depende del ruido. Lo firme es que ningún ajeno medido entra. El más cercano al leer es TTA, que tarda 1,7 veces lo que compacto.

El formato por unidades **no se midió** contra estos 29 ajenos ni en estas 36 obras, así que no figura en esta frontera.

### Dónde ganan otros

- OptimFROG 10 da un archivo más chico que Junco compacto en 22 de las 36 obras. En 20 es además el más chico de todos los ajenos; Junco compacto les gana a todos en 14.
- En las obras de 16 bits, sin la repetitiva, OptimFROG 10 ocupa 1,2 % menos que compacto en total. Con las 36 obras, tarda unas 76 veces lo de compacto al comprimir y 110 al leer.
- TTA comprime en 0,99 del tiempo de compacto, con archivos 12,9 % más grandes, en las 32 obras sin las repetitivas. Con las 36, en 0,98.

## Con y sin SIMD

**Lo publicado antes como «sin SIMD» para este formato no vale.** Al compilar esa variante en la Mac, partes del códec siguieron usando NEON: el programa tenía unas 19.500 instrucciones vectoriales y el FLAC con el que se comparaba, casi ninguna. Los archivos y la exactitud no se ven afectados; los tiempos, sí. Se retiraron todos esos cocientes. No hay una medición válida de compacto sin SIMD.

Un indicio de que importa: en ocho obras, aun con esa ayuda, compacto leyó con entre 0,69 y 1,24 de los ciclos de FLAC -8 sin MD5. O sea que sin SIMD pierde al leer en algunas. En el formato por unidades esa variante sí está limpia.

### Programa final

Es el del laboratorio (`AudioCompression/35_junco_universal`), del que sale el código de este repositorio. Obras de desarrollo, siete rondas ([programa_final.csv](../datos/programa_final.csv)). SSE2, la variante de cualquier PC de 64 bits, corrió con Rosetta y es orientativa.

| Contra FLAC -8 al comprimir | NEON | SSE2 |
|---|---:|---:|
| Compacto | 0,491 | 0,546 |
| Compacto, peor obra | 0,81 | 0,91 |
| Compacto fuerte | 0,911 | 0,933 |
| Compacto fuerte, peor obra | 1,93 | 1,88 |

| ns por par, compacto | NEON | SSE2 |
|---|---:|---:|
| Comprimir | 20,5 | 40,8 |
| Leer | 7,4 | 18,0 |

El FLAC para x86 de estas mediciones estaba compilado sin detectar SSE ni AVX, lo que podía perjudicarlo. Se repitió en tres obras con uno bien compilado: al comprimir, los ciclos de Junco pasaron de entre 0,39 y 0,61 de los de FLAC a entre 0,35 y 0,58, y al leer, de entre 0,60 y 0,75 a entre 0,59 y 0,73. La conclusión no cambia, pero las cifras de la tabla son con el FLAC viejo.

Las tres variantes escribieron el mismo archivo en las 67 obras, y las 1.072 lecturas de compacto dieron el audio exacto.

### Ocho hilos

Ocho obras, tiempo de reloj, contra Junco 1 con ocho hilos. No decidía nada.

| | Compacto | Compacto fuerte | FLAC -8 |
|---|---:|---:|---:|
| Comprimir | 1,18 | 2,29 | 1,72 |
| Leer | 1,04 | 1,03 | 9,16 |

FLAC no reparte la lectura entre hilos.

## Memoria

Máximo de memoria al comprimir, un hilo, 67 obras de desarrollo ([memoria_final.csv](../datos/memoria_final.csv)). En MiB: obra mediana y peor obra.

| | NEON | SSE2 |
|---|---:|---:|
| Compacto, antes | 96,9 y 811,2 | 100,4 y 815,3 |
| **Compacto, final** | **17,5 y 25,8** | 21,3 y 28,3 |
| Compacto fuerte, final | 22,2 y 46,8 | 26,7 y 56,1 |
| FLAC -8 | 2,3 y 2,4 | 4,2 y 4,2 |

Una obra de 180 minutos usa 20,9 MiB con compacto. Usar menos memoria cuesta entre 5 y 10 % más de tiempo.

En el examen, con el programa anterior y cuatro obras, compacto usó entre 185 y 239 MiB al comprimir y entre 8 y 45 al leer ([memoria_examen.csv](../datos/memoria_examen.csv)). Al leer, algunas obras con pasajes repetidos llegan a 72.

## Solo tamaño: HALAC, TAK oficial y LA

Son programas para Windows. Se los corrió emulados, así que el tamaño vale y la velocidad no. Las obras son de desarrollo, lo que favorece a Junco.

| | Obras | Ocupa, contra Junco compacto | Junco compacto más chico en |
|---|---:|---:|---:|
| HALAC 1.11.0, nivel 8 | 67 | 2,9 % más | 36 de 67 |
| — solo 24 bits | 29 | 0,4 % más | 13 de 29 |
| TAK 2.3.3, `-p4m` | 61 | 4,1 % más | 59 de 61 |
| LA 0.4, `-high` | 21, todas de 16 bits | 7,0 % más | 11 de 21 |

En 24 bits, HALAC gana en más obras que Junco. Es la comparación que más podría cambiar la frontera, porque es un programa pensado para ser rápido.

Fuente: `AudioCompression/23_g19/resultados/pc/`, contra los archivos de `AudioCompression/35_junco_universal/resultados/bytes.csv`.

## Lo que falta

- **Una PC real,** con Windows o Linux. Tampoco se compiló con g++.
- **Junco por unidades contra los 29 ajenos** que no son FLAC.
- **Junco compacto sin SIMD,** con una variante bien compilada.
- **La velocidad de HALAC, TAK oficial y LA.** TAK está en la tabla con TAKX, otra implementación, que no representa la velocidad del original.
- OptimFROG sin emular.
- Los niveles más lentos de TAKX y Dana. TAKX 2 en formato TAK y Sac se corrieron solo en ocho obras, como referencia y fuera de la frontera.
- Shorten y MPEG-4 SLS.
- FLAC -5 sin MD5, que probablemente comprima más rápido que Junco compacto.
- **Repetir los tiempos con este repositorio.** Se comprobó que con compacto, en cinco obras, escribe los mismos bytes que el programa final del laboratorio, con tiempos parecidos. El examen completo no se repitió.

## Cuánto confiar

- **El ahorro contra Junco 1 es firme en signo y chico en tamaño.** Ninguna obra creció. Sin las cinco que más ganan, compacto queda en 0,574 %. Hay dos obras cuya procedencia es dudosa (`g21_24_folk_2` y `g21_24_rock_2`); sin ellas da 0,650 %.
- **El ahorro contra FLAC depende mucho de la música.** El intervalo con las 36 obras va de 6,5 a 20,4 %.
- **Los tiempos contra FLAC son estables en esta máquina:** entre rondas, el cociente al comprimir fue de 0,418 a 0,420. En otra máquina pueden cambiar.
- **Las 36 obras ya están gastadas.** Si se ajusta algo mirando sus resultados, hacen falta obras nuevas para volver a confirmar.

## Archivos de datos

| Archivo | Contenido |
|---|---|
| [confirmacion_unidades.csv](../datos/confirmacion_unidades.csv) | Por unidades: las 45 obras de confirmación, bytes y cocientes contra FLAC -8 |
| [unidades_desarrollo.csv](../datos/unidades_desarrollo.csv) | Por unidades: 67 obras, cinco perfiles y nueve niveles de FLAC; bytes, instrucciones y ciclos |
| [unidades_acceso.csv](../datos/unidades_acceso.csv) | Bytes para abrir y saltar, y tamaño de los compactos, en las 67 |
| [frontera.csv](../datos/frontera.csv) | Tamaño y tiempos de los 33, con las 36 obras |
| [compresores.csv](../datos/compresores.csv) | Nombre, versión y opciones |
| [bytes_por_obra.csv](../datos/bytes_por_obra.csv) | Bytes de cada obra con cada compresor |
| [tiempos_por_obra.csv](../datos/tiempos_por_obra.csv) | Tiempo de procesador de cada obra y ronda, en ns |
| [tiempos_rutas.csv](../datos/tiempos_rutas.csv) | Lo mismo para NEON, escalar y SSE2, y para FLAC sin MD5. Las filas de Junco «escalar» no valen: ver arriba |
| [memoria_examen.csv](../datos/memoria_examen.csv), [memoria_final.csv](../datos/memoria_final.csv) | Memoria máxima |
| [programa_final.csv](../datos/programa_final.csv) | Tiempos del programa final |
| [camino.csv](../datos/camino.csv), [aportes.csv](../datos/aportes.csv) | Qué aportó cada pieza |
| [manifiesto.csv](../datos/manifiesto.csv) | Las 36 obras: título, artista, licencia, origen y huella del archivo original |

`graficos.py` recalcula la frontera desde los bytes y los tiempos por obra, y se detiene si no coincide con `frontera.csv`.

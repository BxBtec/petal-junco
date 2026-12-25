# Junco por unidades

Versión de Junco pensada para superar a FLAC también al abrir y al saltar. Cada unidad de 2048 pares se lee sola. Es otro formato: el programa y el reproductor de este repositorio todavía no lo abren.

## Confirmación, 25 de diciembre de 2026

45 obras que no se usaron para diseñarla, perfil `normal`, un hilo, Apple M5 Max. Rival: `flac -8` sin MD5, relleno ni tabla de saltos. [Reglas](PROTOCOLO.md) y [datos por obra](reserva.csv).

| Junco / FLAC | Promedio | Peor obra | Obras perdidas |
|---|---:|---:|---:|
| Tamaño | 0,979 | 0,999 | 0 |
| Instrucciones al comprimir | 0,435 | 0,515 | 0 |
| Memoria al comprimir | 0,828 | 0,846 | 0 |
| Instrucciones al leer | 0,675 | 0,790 | 0 |
| Memoria al leer | 0,810 | 0,820 | 0 |

Las 45 vuelven exactas. En total ocupan 1,68 % menos que en FLAC.

En las 67 obras de desarrollo, con el escritor anterior y el mismo formato, un salto de 4096 pares bajaba 17,45 KB contra 23,72 de FLAC. Los perfiles `minimo`, `rapido`, `medio`, `normal` y `fuerte` cubren entre todos los niveles −0 a −8: para cada uno hay un perfil más chico y con menos instrucciones en las 67.

## Usar

```sh
sh compilar.sh neon
construido/escribir_neon normal entrada.wav salida.uni
construido/leer_neon salida.uni vuelta.wav
```

Acepta WAV estéreo de 16 o 24 bits.

## Qué falta

- El contenedor completo: índice, etiquetas, tapa, huella del audio y transmisión en vivo. Hoy hay una cabecera mínima y un control por unidad.
- Pierde contra FLAC en silencio, valores constantes, ruido puro, algunos tonos de 24 bits y clips muy cortos.
- No se midió en una PC real. Traducido por Rosetta, pierde contra los niveles más rápidos en parte de las obras.
- Ocupa cerca de 5 % más que Junco 1, sobre todo en música de bucles, porque no cita pasajes anteriores.

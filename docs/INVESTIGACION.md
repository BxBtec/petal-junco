# Investigación

Qué se probó hasta llegar a Junco, qué quedó y qué se descartó, con el número que lo decidió y la carpeta donde está el detalle.

Las carpetas son del laboratorio `AudioCompression/`, que no forma parte de este repositorio. Las notas de `radar/` están en la carpeta de al lado. Los términos técnicos se explican en [COMO-FUNCIONA.md](COMO-FUNCIONA.md) y el examen final, en [MEDICIONES.md](MEDICIONES.md).

Hay dos etapas. La primera terminó en el formato **compacto**; la [segunda](#segunda-etapa-ganarle-a-flac-en-todo), en el formato **por unidades**, que es el predeterminado. En la primera, «normal» y «fuerte» son los perfiles que hoy se llaman `compacto` y `compacto-fuerte`.

## Cómo leer los números

- Un **ahorro** positivo es un archivo más chico. Siempre se dice contra qué.
- Los tiempos son cocientes: 0,90 es 10 % más rápido.
- Los porcentajes de filas distintas **no se suman ni se comparan** sin mirar la referencia y las obras: cambian de una prueba a otra.
- **Desarrollo** son las obras con las que se elige; un resultado ahí es optimista. **Validación** son 13 obras aparte, que se fueron gastando. El **examen** son 36 obras nuevas, medidas una vez.
- «Corte» es el mínimo que se había fijado antes de medir.
- **Los tiempos «sin SIMD» o «escalar» de la primera etapa no valen.** Se descubrió después que esa variante de Junco conservaba instrucciones vectoriales y la de FLAC no ([MEDICIONES.md](MEDICIONES.md#con-y-sin-simd)). Quedan anotados porque decidieron en su momento.

## Las generaciones, de la 1 a la 19

La pregunta inicial era si una onda compartida entre todas las canciones podía ahorrar espacio. La respuesta fue no. El recorrido llevó a lo que sí funciona.

| Generación | Qué probó | Resultado | Carpeta |
|---|---|---|---|
| G1 | Una onda aprendida, común a todos los archivos | El control **sin** onda explicó el 99,36 % del ahorro contra FLAC | `02_generacion_1` |
| G2 | Una tabla que genera filtros | Un filtro común ajustado por tramo ocupó 121.398 bytes menos que la tabla | `03_generacion_2` |
| G3 | Mezcla de onda y filtros | 0,067 % sobre los filtros de G2; casi nada vino de la onda | `05_generacion_3` |
| G4 y G5 | Corrección cada 16 muestras, con y sin red neuronal | 0,95 % menos que FLAC -8; sin red dio casi lo mismo | `07_g4`, `09_g5` |
| G6 | Doce transformaciones reversibles con selector | 0,626 % menos que FLAC -8 | `10_g6` |
| G7 | Elegir la transformación con una red entrenada con JEPA | Peor que G6 | `11_g7` |
| G8 | Seguir los armónicos de un instrumento | 2,00 % en tomas de instrumentos solos, con lectura más lenta | `12_g8` |
| G9 y G10 | Armónicos en canciones completas y con pistas separadas | 0,123 y 0,127 %: en una mezcla casi desaparece | `13_g9`, `14_g10` |
| G11 | Predecir un canal con el otro | 0,740 %, leyendo 39,1 % más lento | `15_g11` |
| G12 | Regalarle al lector las escalas de error | Tope ideal de 1,417 %; al cobrarlas, el archivo creció 0,508 % | `16_g12` |
| G13 | Predecir las muestras impares desde las pares | 0,401 % sin red y 0,385 % con red; el corte era 5 % | `17_g13` |
| G14 | Reconstruir octavas de graves a agudos con JEPA | 1,106 % **más grande**; el predictor directo ahorró 0,708 % | `18_g14` |
| G15 y G16 | Reconocer un motivo aunque cambien el tempo o la versión | Reconoce las notas, pero no ahorra bytes: la melodía coincide y la onda no | `19_g15`, `20_g16` |
| G17 | FLAC estándar con más búsqueda al comprimir | 0,131 %, con seis veces el tiempo | `21_g17` |
| G18 | Detectar niveles de amplitud sin usar | 1,71 % en total; todo vino de dos conciertos | `22_g18` |
| G19 | Octavas, pasajes repetidos, niveles, predicción y rANS en un formato propio | **Junco 1 y Arco 1** | `23_g19` |

Hubo además una rama sobre códecs neuronales con pérdida (`06_pareto`). No es comparable: ahí el audio cambia.

**Junco 1** se probó en 31 obras reservadas: 8,64 % menos que FLAC -8 (intervalo de 95 %: 5,18 a 12,99), 30 de 31 archivos más chicos, 2,95 veces más rápido al comprimir y 2,13 al leer, a un hilo (`23_g19/resultados/panel/g19-1/JUNCO.md`). **Arco 1** es el perfil que busca el archivo más chico y acepta tardar mucho más.

## Dónde quedaba margen

Antes de seguir se desarmaron los archivos de Junco 1 (`25_margen`, 80 obras).

| Parte | Del archivo |
|---|---:|
| Errores de predicción | 99,6 % |
| — incluidos los bits bajos que van sin comprimir | 74,2 % |
| Todo lo demás: parámetros, referencias, mapas y cabeceras | 0,38 % |

Los números son del informe y están redondeados. Un codificador ideal para los mismos errores ahorraría como mucho 0,51 %. De ahí salió la dirección: predecir mejor, y hacerlo desde el compresor para no cargar al lector.

## Lo adoptado

Ahorro y tiempo de comprimir contra Junco 1, cada pieza **sola**, en 67 obras de desarrollo y una ronda ([aportes.csv](../datos/aportes.csv)). No se suman: varias aprovechan lo mismo. El recorrido acumulado está en [camino.csv](../datos/camino.csv).

| Pieza | Ahorro | Comprimir | Leer | En | Carpeta |
|---|---:|---:|---:|---|---|
| Autocorrelaciones más rápidas (las cuentas previas al predictor) | 0,001 % | 0,910 | 1,001 | normal y fuerte | `26_carriles` |
| Árbol de mitades | 0,253 % | 1,049 | 0,967 | normal y fuerte | `32_fractal` |
| Órdenes de los dos canales elegidos en conjunto; incluye el árbol | 0,393 % | 1,229 | 0,983 | normal y fuerte | `33_escritor` |
| Cortes óptimos del rANS | 0,129 % | 1,023 | 1,001 | normal y fuerte | `31_cortes`, `33_escritor` |
| Más búsqueda de pasajes, con tope de trabajo | 0,144 % | 1,213 | 1,005 | fuerte | `25_margen`, `33_escritor` |

La segunda pasada del ajuste, solo en fuerte, suma 0,086 puntos: sin ella fuerte queda en 0,654 % y con ella en 0,740 %.

De dónde salió cada una:

- **El árbol** salió de una exploración sobre fractales. En validación ahorró 0,242 % y achicó 12 de 13 obras. No es un invento: MPEG-4 ALS ya partía bloques así.
- **La elección conjunta** salió de revisar JEPA. La red no servía, pero el análisis mostró que el lector paga el orden mayor de los canales y que nadie lo estaba cobrando.
- **Los cortes** salieron de una idea de concursos de programación chinos: contar piezas y restar juntas. En un sondeo previo mejoró 38 de 38 obras. Había fallado un corte de tiempo anterior (2,55 ns contra 2,0) y entró después, con otro presupuesto.

### Lo que no cambia el tamaño, pero hace falta

| Trabajo | Resultado | Carpeta |
|---|---|---|
| Lector rápido sin SIMD | 0,745 del tiempo anterior en escalar y 0,728 en SSE2; pasó de 1,17 a 0,87 de FLAC -8 en escalar | `30_universal` |
| Compresor rápido sin SIMD | De 1,171 a 0,467 de FLAC -8; con archivo único, 0,440 | `34_escritor_universal` |
| El mismo archivo en toda máquina | 160 de 160 casos; tamaño ±0,001 %; en NEON comprime 14 % más lento | `34_escritor_universal` |
| Un solo programa con poca memoria | De 811 a 26 MiB en la peor obra | `35_junco_universal` |

## Lo descartado

### Redes neuronales

| Idea | Número | Motivo | Dónde |
|---|---|---|---|
| Red grande que predice, para después achicarla | 1,71 % sobre Junco 1 [1,39 a 2,07], 2,34 millones de parámetros | El corte era 3 %. Es el tamaño ideal, sin un códec que lo escriba, y no se midió su velocidad | `24_g20` |
| JEPA en el compresor o en el lector | Entre −0,002 y +0,022 % | Aprende a reconocer el contexto, y eso no son bytes. Ni con la respuesta correcta en la mano mejoraba 0,06 % | `../radar/research_notes/junco-pareto/jepa.md` |

### Predicción más pesada al leer

| Idea | Número | Motivo | Dónde |
|---|---|---|---|
| Filtro que se ajusta en cada muestra (NLMS) | De 0,146 a 0,279 %, eligiendo con el resultado a la vista | La versión corta no llega al ahorro pedido (0,25 %) y tarda 7,4 ns contra un corte de 6; las largas son más lentas | `27_nlms` |
| Leer en carriles de 16 bits, variante A | Leer 0,892 y comprimir 0,890 | Mismo tamaño. Sin SIMD leía entre 1,115 y 1,250 veces Junco 1 | `26_carriles` |
| Carriles, variante B | 0,234 % menos, leer 0,974 | Lo mismo sin SIMD; además pide otro formato | `26_carriles` |
| Orden por fila de carriles (D) | Leer 0,869 (rápida) y 0,946 (chica) | La chica no cumple sin SIMD; las dos piden otro formato | `26_carriles`, `30_universal` |
| Versión E: carriles, mejor predicción y más búsqueda | 0,961 % menos, leer 0,976 | Comprimía a 1,100 de FLAC -8 y el corte era 1,00. Sin SIMD leía a 1,225 | `26_carriles` |
| Bandas de 64 coeficientes | 0,264 % sobre fuerte | Casi duplican el tiempo de lectura; sin SIMD, mucho peor | `36_mas_ahorro` |
| Bandas recursivas e interpolador por grupo | 0,03 % y cerca de 2 % más grande | No rinden | `36_mas_ahorro` |

### Escribir mejor los errores y las decisiones

| Idea | Número | Motivo | Dónde |
|---|---|---|---|
| Escala de error prestada del pasado, sin transmitirla | 0,401 % **más grande** y 2,0 ns más al leer | Los tramos variables de Junco ya recogen ese ahorro | `../radar/research_notes/junco-pareto/traduccion.md` |
| Elegir izquierda y derecha en lugar de centro, por grupo | 0,023 % | Hay que comprimir cada grupo dos veces | `33_escritor` |
| Dos formas de cabecera, a elegir por grupo | 0,108 % sola | Hay que comprimir cada grupo dos veces | `33_escritor` |

### Fractales

| Idea | Número | Motivo | Dónde |
|---|---|---|---|
| Copiar una octava desde otra | 0,081 % contra 0,078 % del control al azar | Es azar | `32_fractal` |
| Árbol en lugar de la etapa que se ajusta sola | 0,210 % más grande, leer 0,926 | Dos obras pierden mucho | `32_fractal` |
| Archivo por capas, que se puede recortar | 0,216 % más grande | Falla en tamaño, y recortado suena peor que WavPack híbrido | `32_fractal` |

### Otras búsquedas

| Idea | Número | Motivo | Dónde |
|---|---|---|---|
| Archivo que casi no cambia al editar la música | Al recortar el comienzo, reenvía 0,13 a 0,19 % en vez de todo | De nicho, y cortar el WAV en trozos y comprimirlos con FLAC resultó mejor en 13 de 13 obras | `29_descubrimiento` |
| Predecir hacia atrás en el tiempo | 0,034 % en 16 bits y 0,017 % en 24 | El efecto existe, pero es muy chico | `29_descubrimiento` |
| Borrar bits poco audibles | Peor que quitarlos de la onda | Además deja de ser sin pérdida | `29_descubrimiento` |
| Reproducir el ruido que agrega Audacity al exportar | Se halló en cinco de cinco grabaciones buscadas a propósito; sin confirmar | De nicho: se cerró sin seguir | `29_descubrimiento` |
| Relevar la técnica china | Nada que cambie la frontera | Usa piezas que Junco ya tiene | `../radar/research_notes/junco-pareto/china-tecnica.md` |

### ¿Se puede ahorrar 1 % más que fuerte?

Con este formato, no (`36_mas_ahorro`, 40 obras de desarrollo). Eligiendo en cada grupo lo mejor de todo lo probado, con el resultado a la vista:

| Tiempo de lectura que se acepta sumar | Techo de ahorro sobre fuerte |
|---:|---:|
| 0,5 % | 0,20 % |
| 15 % | 0,48 % |
| 100 % | 0,86 % |
| sin tope (resultó 120 %) | 0,87 % |

El mejor perfil real que cumplía los requisitos daba 0,242 %, con 16 % más de lectura y 48 % más de compresión. También se pensó en un perfil «máximo», que buscara pasajes sin tope: 0,147 % menos que fuerte y 1,30 veces su tiempo al comprimir. No se agregó porque habría pasado a FLAC -8.

Arco 1 ahorró 0,79 % sobre fuerte en esas 40 obras y 1,58 % en el examen. La diferencia es de las obras: el techo de esta tabla no vale para cualquier colección.

## El examen y la elección final

1. El 23 de diciembre de 2026 se congelaron normal y fuerte y se midieron una vez en 36 obras nuevas. **Normal pasó los ocho requisitos; fuerte falló el de lectura** por 0,0046 (`28_confirmacion/examen`). El octavo, leer sin SIMD, se retiró después por la falla de compilación.
2. Durante unas horas se prefirió fuerte, con la idea de que el ahorro vale más que la velocidad.
3. Al medir el programa final, la diferencia resultó de 0,2 % en desarrollo y 0,4 % en el examen, a cambio de casi el doble de tiempo. Se eligió **normal** como predeterminado.

## Segunda etapa: ganarle a FLAC en todo

Compacto ocupaba menos que FLAC en todas las obras probadas, pero perdía en otras cosas: abrir pedía 12 KB contra 6,5, saltar 262 contra 24 y comprimir hasta 28 MiB de memoria contra 2. La meta pasó a ser ganar en todo y en todas las obras, gastando parte de la ventaja de tamaño.

### El camino

| Idea | Resultado | Decisión | Carpeta |
|---|---|---|---|
| Grupos de 1,5 s en vez de 5,9 | 0,16 % más grande; empezar pide 155 KB en vez de 614 | No alcanza: un salto podía arrastrar 102 MB de citas | `39_streaming` |
| Reordenar las octavas para sonar antes | 70 KB para empezar en vez de 587, sin agrandar | Superada por la siguiente | `40_matematica` |
| Ordenar cada tramo por cuándo hace falta | 9,2 KB para empezar, 0,02 % más chico, leer 5,5 % más lento | Funciona, pero no arregla los saltos | `42_alternativas_arranque` |
| Cobrar las citas según lo que obligan a bajar | Salto medio de 277 KB, 0,33 % más grande | Con varios hilos falló; se corrigió después | `41_alternativas_saltos` |
| Las dos juntas | 0,576 % más grande en 45 obras reservadas; el límite era 0,50 | **No pasó la confirmación** | `43_combinacion` |
| Sacar las citas | 2,43 % más grande que compacto, todavía 4,60 % menos que FLAC -8 | Sí: sin citas no hay arrastre | `47_citas_sin_arrastre` |
| Puntos de entrada cada 2.048 pares, con octavas | Gana los saltos en las 67, pero abre con más bytes que FLAC | Superada | `46_puntos_de_entrada`, `52_mejores_entradas` |
| **Unidades de 2.048 pares que se leen solas** | 1,92 % menos que FLAC -8, y gana al abrir, al saltar y al leer | **Adoptada** | `45_unidades_chicas` |
| Lector nuevo, con tablas enteras | Menos instrucciones, ciclos y memoria que `flac -d` en las 67 | Adoptado | `53_pc_y_memoria` |
| Compresor barato con cinco perfiles | Un perfil gana a cada nivel de FLAC, de `-0` a `-8`, en las 67 | Adoptado | `57_escritor_unidades` |
| Confirmación única, 45 obras | Gana en tamaño, instrucciones y memoria en las 45 | **Pasó** | `60_verificacion` |

### Lo descartado en esta etapa

| Idea | Número | Motivo | Carpeta |
|---|---|---|---|
| Limitar cuántas citas se encadenan | Entre 1,35 y 1,70 % más grande | Cobrar resultó más barato que prohibir | `40_matematica` |
| Unidades de 512 y 1.024 pares | Con 512, 55 obras quedan más grandes que FLAC; con 1.024, 12 | Con 2.048, ninguna | `51_margen` |
| Celdas con octavas en vez de unidades | 3,57 % menos que FLAC, pero sin SIMD leen con 1,73 veces sus instrucciones | Pierden al leer | `52_mejores_entradas`, `55_piezas_en_celdas` |
| Un filtro que aprende muestra a muestra, en unidades | Techo de 0,21 puntos con 4.096 pares | El corte era 0,3 | `51_margen` |
| Escala de error sin transmitir, en celdas | 0,09 % más grande | No ahorra | `55_piezas_en_celdas` |
| Un respaldo que copie los marcos de FLAC | Nunca superó a FLAC en 1.274 archivos | Obliga a correr también un compresor como FLAC | `50_donde_pierde` |

### Lo que quedó en borrador

Un contenedor con índice, huella del audio, reparación de daños y transmisión en vivo (`59_contenedor_unidades`). En las 67 obras de desarrollo pesa menos que las unidades sueltas. No está en este repositorio.

## Qué queda abierto

- Medir en una PC real y comparar la velocidad de HALAC y TAK oficial.
- Medir el formato por unidades contra los compresores que no son FLAC.
- Sumarle el contenedor con índice.
- Mono y multicanal.
- Un predictor mejor. La red de `24_g20` mostró que queda algo por encontrar, y que no es barato.

# Cómo funciona Junco

Este documento explica los dos formatos sin suponer conocimientos previos. La disposición exacta de los bytes está en [UNIDADES.md](UNIDADES.md) y [FORMATO.md](FORMATO.md).

## La idea en un párrafo

El audio digital es una lista de números: 44.100 por segundo y por canal en un CD. Cada número se llama **muestra**, y una muestra izquierda con su derecha forman un **par**. La música cambia de a poco, así que cada muestra se puede adivinar bastante bien a partir de las anteriores. Junco guarda las instrucciones para adivinar y, después, los errores. Como los errores son números mucho más chicos que las muestras, ocupan menos. El lector hace la misma adivinanza, le suma el error guardado y obtiene la muestra original, exacta.

Casi todo el archivo son esos errores: el 99,6 % en Junco 1. Achicarlos es el trabajo.

## Junco por unidades

Es el formato predeterminado, el de los perfiles `minimo` a `fuerte`. El código está en `codec/unidades/`.

```
WAV → unidades de 2.048 pares → dos canales → predicción → cruce → rANS → .petal
```

**Unidades que se leen solas.** La obra se corta cada 2.048 pares, unos 46 milisegundos. Cada unidad trae todo lo necesario: para saltar a un punto alcanza con leer la que lo contiene. El precio es que cada una tiene que explicar de nuevo cómo predecir, y que no puede citar un pasaje anterior.

**Dos canales.** Se guarda la combinación que ocupe menos: izquierda y derecha, centro y diferencia, o un canal y la diferencia.

**Predicción.** Cada muestra se estima con una suma de las anteriores, multiplicadas por coeficientes; el formato admite hasta 48. La unidad se puede partir en mitades, hasta tramos de 512, si a cada parte le conviene un predictor distinto. Cada coeficiente se guarda como uno de 85 valores posibles con tablas que ya conocen cuáles son frecuentes, así que explicar el predictor cuesta poco.

**Un arranque sin historia.** La primera muestra no tiene de dónde predecirse, la segunda tiene una sola anterior, y así. En vez de guardarlas enteras, se usa un predictor que crece de a un coeficiente.

**Cruce.** Un filtro corto, de hasta 17 coeficientes, descuenta del error de un canal lo que se parece al del otro.

**Escribir los errores.** Se usa rANS, que gasta pocos bits en lo frecuente y muchos en lo raro. Cuatro estados avanzan a la vez para aprovechar el procesador. Al terminar, el espacio que sobra en esos estados se usa para guardar los demás datos de la unidad: por eso la cabeza ocupa tan poco.

**Por qué cuesta poco comprimir.** El compresor calcula una vez las estadísticas de la señal, con números enteros, y decide todo a partir de ellas en vez de probar cada opción. Los perfiles se diferencian en cuántas opciones comparan. Hay además un tope de trabajo para el lector: unos 24 coeficientes por muestra.

**Memoria.** Se trabaja con una unidad por vez, así que el uso no depende del largo de la obra.

Lo que sigue explica el formato compacto. Varias piezas son las mismas.

## Junco compacto

Es el de los perfiles `compacto` y `compacto-fuerte`. Entre paréntesis figura el archivo de `codec/nucleo/` donde está cada parte.

```
WAV → grupos → escalas de amplitud → pasajes repetidos → centro y diferencia
    → seis octavas → predicción → el otro canal → ajuste fino → rANS → .petal
```

El lector recorre el camino al revés.

## 1. Grupos

La obra se corta en grupos de 262.144 pares, unos 5,9 segundos a 44,1 kHz (`onda/grupos.hpp`). Cada grupo lleva su tamaño y un **CRC**, un número de control que delata si el archivo se dañó. Hay otro CRC para el audio entero.

Los grupos sirven para tres cosas: saltar a un punto de la obra sin leer lo anterior, comprimir varios a la vez y usar poca memoria. Se escriben siempre en orden, así que el archivo es idéntico con uno o con treinta y dos hilos. Si un grupo no gana nada al comprimirse, se guarda tal cual.

## 2. Escalas de amplitud

Algunas grabaciones pasaron por un cambio de volumen o una conversión que dejó valores imposibles: por ejemplo, solo aparece uno de cada tres números. Junco lo detecta, guarda qué valores existen y comprime la posición de cada uno en esa lista, que es un número más chico (`onda/ganancia.hpp`, `onda/alfabeto.hpp`, `onda/mapa18.hpp`). Las excepciones se guardan aparte. En la mayoría de las obras no hay nada que aprovechar y este paso no hace nada.

## 3. Memoria de pasajes repetidos

Un loop de batería o un sample vuelven muchas veces. Junco los busca así (`ruta/votos.hpp`, `faro/`, `memoria/motivos.hpp`):

1. Cada 512 muestras toma una firma de los picos de la onda.
2. Cuando dos firmas coinciden, votan por la distancia que las separa. Con cuatro votos, esa distancia es candidata.
3. Resta el pasaje anterior, multiplicado por un peso para compensar cambios de volumen.
4. Si el grupo queda más chico, se queda con la resta. Si no, la descarta.

La distancia mínima es un cuarto de segundo y la máxima, unos 16,8 millones de pares: más de seis minutos a 44,1 kHz. Es lo que explica los ahorros de 27 a 59 % en las cuatro obras repetitivas del [examen](MEDICIONES.md). Sin mirar el pasado, los archivos de las 67 obras de desarrollo crecerían 2,33 %.

## 4. Centro y diferencia

Los dos canales suelen parecerse. En lugar de izquierda y derecha se guardan el promedio y la resta. Parece que el promedio redondeado perdiera información, pero la resta dice si hubo redondeo, de modo que se puede volver atrás sin error.

## 5. Seis octavas

La señal se separa en bandas de frecuencia: la mitad más aguda, después la mitad aguda de lo que queda, y así hasta seis niveles (`onda/arbol.hpp`, `ruta/silbo.hpp`). Cada banda tiene un comportamiento más parejo que la mezcla y se predice mejor.

Los filtros comunes trabajan con decimales y pierden precisión. Acá se usa **lifting**: se modifica una mitad de las muestras usando la otra, con cuentas enteras. Como la otra mitad no cambió, el lector puede repetir la misma cuenta y deshacerla exactamente.

## 6. Predicción lineal

En cada bloque de hasta 4.096 muestras, la muestra siguiente se estima como una suma de las anteriores, cada una multiplicada por un coeficiente (`onda/lpc.hpp`). La cantidad de muestras que se miran es el **orden** del predictor. Un orden alto adivina mejor, pero hay que guardar más coeficientes y el lector hace más multiplicaciones. Junco usa hasta orden 48.

Las cuatro decisiones que siguen las toma solo el compresor. El lector las recibe hechas, y por eso mejorarlas no lo hizo más lento.

### Árbol de mitades

Un bloque puede tener un golpe en el medio, y un único predictor sirve mal para las dos partes. Junco prueba partir 4.096 muestras en dos de 2.048, éstas en dos de 1.024 y éstas en dos de 512 (`onda/diadico.hpp`). Después recorre el árbol desde abajo y conserva cada corte solo si ahorra más de lo que cuesta anotarlo.

Es barato porque las estadísticas de un bloque son la suma de las de sus mitades: se calculan una vez, abajo, y se suman hacia arriba. La idea quedó de una investigación sobre fractales. Partir bloques en forma recursiva ya existía en MPEG-4 ALS.

### Los dos canales, elegidos en conjunto

El lector procesa los dos canales juntos y, en cada tramo, trabaja con el orden mayor de los dos. Si un canal pide orden 8 y el otro 32, paga 32 por los dos. Junco 1 elegía cada canal por separado y no veía ese costo.

Ahora se eligen a la vez (`onda/conjunto.hpp`). Para cada tramo se comparan los bits que ahorra un orden mayor con un precio por el tiempo que le suma al lector. Fue la pieza que más aportó: sola ahorra 0,393 %, y ya incluye el árbol.

### Nivel parejo

Antes de calcular los coeficientes, la señal se nivela cada 128 muestras, para que una parte fuerte no domine a una suave. El perfil fuerte repite el ajuste usando el error de la primera vuelta en lugar de la señal.

### Cortes óptimos

Los errores se escriben por tramos, y cada tramo declara qué tan grandes son. Con tramos cortos la descripción es más precisa; con tramos largos hay menos descripciones que guardar. Junco evalúa todas las formas de repartir unidades de 32 muestras en tramos de 32 a 1.024 y se queda con la más barata (`onda/cortes.hpp`). Usa **programación dinámica**, un método que encuentra la mejor combinación sin probarlas una por una.

## 7. Lo que queda en común

Después de predecir, el error de un canal todavía puede parecerse al del otro. Un filtro corto, de hasta 25 coeficientes, usa uno para estimar el otro (`onda/cruce.hpp`).

Por último, una etapa pequeña mira las últimas muestras y se corrige sola a medida que avanza. El lector hace lo mismo, así que no hay que guardar sus coeficientes. Como cuesta tiempo de lectura, se prende grupo por grupo, solo donde ahorra lo suficiente (`ruta/silbo/causal.hpp`).

## 8. Escribir los errores: rANS

Los errores chicos son frecuentes y los grandes, raros. Un **codificador de entropía** aprovecha eso: gasta pocos bits en lo frecuente y muchos en lo raro. Junco usa **rANS** (`onda/ans.hpp`), que comprime casi tanto como permite la teoría y se lee con pocas operaciones.

- Las tablas de frecuencias vienen dentro del programa, no en cada archivo.
- Cuatro estados avanzan intercalados, para que el procesador trabaje en paralelo.
- Los bits más bajos de cada error son casi azar. Se guardan sin comprimir: en Junco 1 eran el 74 % del archivo.

## Por qué el archivo sale igual en toda máquina

Dos procesadores pueden redondear distinto una misma cuenta con decimales. Eso nunca afectó al audio, porque el lector trabaja con enteros. Pero el compresor podía elegir un predictor apenas diferente y escribir otro archivo, también correcto. Se resolvió así:

- Las estadísticas de la señal se calculan con enteros (`onda/entera.hpp`).
- Los logaritmos, senos y exponenciales son propios, y las sumas van en un orden fijo (`onda/fijo.hpp`).
- El compilador tiene prohibido fusionar multiplicaciones con sumas (`-ffp-contract=off`).
- zlib, que comprime la descripción de los pasajes repetidos, va incluida en una versión fija.

Las tres variantes —NEON para ARM, SSE2 para x86 y una sin instrucciones especiales— escribieron el mismo archivo en las 67 obras de desarrollo. La última se compiló en la Mac con partes de NEON; sin ellas se probó con señales sintéticas y Rosetta. SSE2 se probó con Rosetta, no en una PC. El costo fue un 14 % más de tiempo al comprimir en la Mac.

## Por qué usa poca memoria

La primera versión cargaba la obra entera, por si un pasaje se repetía: hasta 811 MiB. Pero la obra ya está en el disco. Ahora el compresor hace dos pasadas (`onda/corta.hpp`, `onda/cita.hpp`):

1. En la primera junta los votos de repetición, que ocupan poco.
2. En la segunda comprime grupo por grupo y vuelve a leer del WAV solo los pasajes que necesita. Una memoria de unos 3 MiB evita releer los más usados.

Al final comprueba que las dos pasadas hayan leído lo mismo, por si alguien modificó el archivo en el medio. El máximo bajó a 26 MiB en compacto y a 47 en compacto fuerte, a cambio de entre 5 y 10 % más de tiempo en compacto.

El lector guarda solo los sectores de 2.048 pares que otro grupo va a necesitar.

## Compacto y compacto fuerte

| | Compacto | Compacto fuerte |
|---|---|---|
| Árbol, elección conjunta y cortes óptimos | sí | sí |
| Vueltas de ajuste del predictor | 1 | 2 |
| Búsqueda de pasajes | la de Junco 1 | más candidatos, con un tope de trabajo |
| Obras de más de unos 14 minutos a 44,1 kHz | igual | sin la búsqueda extra |

El tope de trabajo se cuenta en operaciones y nunca con un reloj. Si dependiera del tiempo, el archivo cambiaría según lo ocupada que esté la máquina.

## Etiquetas

El título, el artista y la tapa van en una cola opcional después del audio, de hasta 16 MiB y con su propio CRC (`codec/cola.hpp`). Un archivo sin etiquetas es idéntico al que escribía el laboratorio. Los lectores anteriores a este repositorio rechazan los que tienen cola. Es igual en los dos formatos.

# Formato .petal por unidades (UNI1, versión 1)

Este documento alcanza para escribir un lector de los archivos que producen los perfiles `minimo`, `rapido`, `medio`, `normal` y `fuerte`, sin mirar el código en C++. Donde dice «inválido», el lector tiene que rechazar el archivo. Los perfiles `compacto` y `compacto-fuerte` usan otro formato, descripto en [FORMATO.md](FORMATO.md). Los dos llevan la extensión `.petal` y se distinguen por los cuatro primeros bytes.

[herramientas/lector_unidades.py](../herramientas/lector_unidades.py) sigue estos mismos apartados en Python puro.

## 1. Convenciones

Valen las de [FORMATO.md §1](FORMATO.md#1-convenciones): *little endian*, `>>` aritmético, `zigzag⁻¹`, `s32(x)` y el CRC-32 de zlib. Además:

- Una **palabra** es un `u32`. Un **par** es una muestra izquierda y una derecha del mismo instante.
- `Q = 21`. Los predictores se calculan con enteros de `Q` bits fraccionarios.
- Los datos que se leen «como bits» van del bit más bajo al más alto, y dentro de un campo el primer bit es el menos significativo.

## 2. Archivo

```
cabecera            20 bytes
unidad 0 … unidad k (§3), de N pares; la última puede ser más corta
etiquetas           opcional, iguales a FORMATO.md §13
```

| Byte | Tipo | Campo |
|---:|---|---|
| 0 | u32 | Marca `0x31494E55` («UNI1») |
| 4 | u32 | Frecuencia, de 8.000 a 384.000 |
| 8 | u32 | Pares de la obra, de 1 a 715.827.876 |
| 12 | u16 | `N`, pares por unidad. Siempre 2048 |
| 14 | u8 | Bits: 16 o 24 |
| 15 | u8 | Versión: 1 |
| 16 | u32 | CRC-32 de los 16 bytes anteriores |

Hay `⌈pares / N⌉` unidades. No hay índice: cada unidad dice su largo en los primeros cuatro bytes, así que alcanza con recorrer esas cabezas.

**Cada unidad se lee sola.** No usa ninguna muestra, tabla ni estado de otra.

## 3. Unidad

| Palabra | Contenido |
|---:|---|
| 0 | Bits 0 a 15: `0x754A`. Bits 16 a 31: largo de la unidad en palabras, incluida la cabeza; mínimo 3 |
| 1 | Bits 0 a 23: número de unidad, desde 0. Bits 24 a 31: `modo` |
| 2 | CRC-32 de las palabras 0 y 1 y de todo lo que sigue a la palabra 2 |

| Bit de `modo` | Valor | Significado |
|---:|---:|---|
| 0 | 1 | Unidad corta: la palabra siguiente dice cuántos pares tiene, `n` |
| 1 | 2 | Literal |
| 2 | 4 | Vacía |
| 3 | 8 | El cruce va del segundo canal al primero (§8.1) |
| 4 y 5 | 16 y 32 | Base estéreo, de 0 a 3 (§9) |
| 6 | 64 | La suma del cruce se toma como `s32` (§8.1) |
| 7 | 128 | Un solo estado rANS en vez de cuatro |

Sin el bit 0, `n = N`. En todos los casos `n` tiene que ser `min(N, pares − número·N)`.

- **Vacía sin literal:** `n` pares en cero.
- **Vacía y literal:** sigue un par en PCM, 4 o 6 bytes, que se repite `n` veces.
- **Literal:** siguen `n` pares en PCM, izquierda y derecha intercaladas, 16 o 24 bits *little endian*.
- **Los demás casos:** estados (§4), árbol (§5), errores (§6) y datos sueltos (§7), en ese orden. Se trabaja con `nn = ⌈n / 128⌉ · 128` pares y al final se descartan los que sobran.

## 4. Estados

Sigue el valor inicial de los estados, `u64` cada uno: uno si está el bit 7 de `modo`, cuatro si no. Después vienen palabras que se consumen en orden.

`sacar(x, tabla, P)`, con frecuencias que suman `2^P`:

```
lugar = x mod 2^P
s     = símbolo al que le toca ese lugar; f, su frecuencia; c, la suma de las anteriores
x     = (x >> P)·f + lugar − c
si x < 2^31:  x = x·2^32 + palabra siguiente
```

## 5. Árbol y predictores

Primero el canal 0 completo y después el 1, siempre con el estado 0. Se empieza con una hoja de largo `nn` y nivel 0:

1. Si el largo es mayor que 512 y el nivel es menor que 3, se saca un símbolo con frecuencias `{p, 4096 − p}` y `P = 12`, con `p` = 1600, 2048 y 2048 para los niveles 0, 1 y 2. Si es 0, se parte en dos mitades de nivel siguiente: primero se lee entera la de la izquierda y después la de la derecha.
2. Si no se partió, es una hoja. Se saca su **orden** con la tabla `ORDEN` (`P = 12`, de 0 a 48), que no puede superar el largo.
3. Se saca un índice por cada `k` de 0 a orden − 1, con la tabla `Qk` (`P = 12`, 85 símbolos). El índice es el símbolo menos 42.

## 6. Errores

Son `2·nn` enteros de corrido: los `nn` del canal 0 y los `nn` del canal 1. Se leen por tramos, y un tramo puede empezar en un canal y terminar en el otro.

**Escala** `e`, de 0 a 255, con el estado 0. La primera de la unidad ocupa 8 bits parejos: `e = (x >> 4) mod 256`, `x = (x >> 12)·16 + x mod 16`, y se renormaliza como en §4. Las otras suman a la anterior, módulo 256, un símbolo de `DELTA` (`P = 11`).

**Largo** del tramo: `16 << s`, con `s` de la tabla `LARGO` (`P = 11`). No puede pasarse de lo que falta.

Si `e = 126`, todo el tramo es cero. Si no, con `t = e mod 128`, que no puede ser mayor que 100:

```
fila = 16·(e >> 7) + (t si t < 12; si no, 12 + t mod 4)
k    = (0 si t < 8; si no, (t − 8) >> 2) − ESTRECHAR[fila]
```

El tramo se recorre en bloques de 128 errores o lo que quede. Si `k ≥ 10`, cada bloque empieza con `q·k / 32` palabras que guardan los bits bajos, `k` por error. Después, para cada pareja `i` del bloque, con el estado `i mod 4` (o el único):

1. Los bits bajos `b0` y `b1`, de `k` bits: si `k < 10`, son los `2k` bits bajos del estado, que se corre `2k` lugares a la derecha **sin renormalizar**; si no, salen de las palabras del bloque.
2. `w = sacar(estado, P[fila], 12)`. La parte alta de los dos errores es `w mod 16` y `w >> 4`.
3. Si `w = 255`, es un escape: se lee una palabra y las partes altas son sus 16 bits bajos y sus 16 bits altos.
4. Cada error es `zigzag⁻¹((alto·2^k + bajo) mod 2^32)`.

## 7. Datos sueltos

Al terminar los errores, los bits 31 en adelante de cada estado tienen que valer exactamente 1. Los 31 bits bajos de cada uno guardan datos. Se forma una tira de bits: 31 del estado 0, 31 del 1 y así, y después las palabras que quedan en la unidad. De ahí se lee, en orden:

1. Para cada canal: un bit y, si es 1, cinco bits con `des`, los bits comunes en cero; si no, `des = 0`. Cuatro bits con `qc`. Un bit y, si es 1, dos bits con el orden del **predictor fijo** menos uno.
2. Tres bits que eligen la cantidad de puntas del cruce: 0, 1, 3, 5, 7, 9, 13 o 17.
3. Si no es 0: cuatro bits con `d` y un coeficiente por punta. Cada coeficiente es Exp-Golomb: `g` ceros (hasta 19), un uno y `g` bits con valor `v`; vale `zigzag⁻¹(2^g + v − 1)`.
4. Los arranques de cada canal (§8), primero los del 0.

El predictor fijo sólo es válido con una única hoja de orden 0 y `nn > 8`.

## 8. De errores a señal

### 8.1 Cruce

Si hay puntas, el canal fuente `a` es el 0, o el 1 con el bit 3 de `modo`; `b` es el otro. Con `m = puntas >> 1` y para `i` desde `frío` hasta `nn − 1`:

```
v    = (2^d >> 1) + Σ_j coef[j] · a[i + j − m]        fuera del canal, a vale 0
v    = s32(v) si está el bit 6 de modo
b[i] = s32(b[i] + (v >> d))
```

`frío` es el mayor entre los órdenes de la primera hoja y los órdenes fijos de los dos canales. Se usan los errores tal como se leyeron, antes de cualquier predicción.

### 8.2 Predictor fijo

Los primeros `orden` valores se leen de los datos sueltos, 25 bits con signo cada uno. Los demás suman la predicción de orden 1 a 4: `y₁`; `2y₁ − y₂`; `3y₁ − 3y₂ + y₃`; `4y₁ − 6y₂ + 4y₃ − y₄`, donde `yⱼ` es la muestra `j` lugares atrás. Todo módulo `2^32`.

### 8.3 De índices a coeficientes

La reflexión de un índice `q` es `REFLEXION[|q|]` con el signo de `q`. Se agregan de a una. Con `k` coeficientes ya formados y una reflexión `c`:

```
a'[i] = a[i] − ((c·a[k−1−i] + 2^20) >> 21)     para i de 0 a k − 1
a'[k] = c
```

Si alguno no entra en 32 bits con signo, la unidad es inválida.

### 8.4 Hojas

Las hojas de un canal van seguidas y cada una usa como historia las muestras de la anterior.

**Arranque**, sólo en la primera hoja, para `i` de 0 a orden − 1. Los bits extra salen de atrás para adelante: `extra[k] = min(24, (Σ_{j ≥ k} GANANCIA[|q_j|] + 128) >> 8)`.

```
v    = y[i]·2^extra[i] + extra[i] bits de los datos sueltos
y[i] = s32(v + ((2^20 + Σ_{j<i} a[j]·y[i−1−j]) >> 21))
```

con los `i` coeficientes formados hasta ahí; recién después se agrega la reflexión `i`.

**El resto.** Si `qc = 0`:

```
y[i] = s32(y[i] + ((2^20 + Σ a[j]·y[i−1−j]) >> 21))
```

Si `qc > 0`, los coeficientes se redondean, `f[j] = (a[j] + 2^(20−qc)) >> (21 − qc)`, y la suma se toma en 32 bits:

```
y[i] = s32(y[i] + (s32(2^(qc−1) + Σ f[j]·y[i−1−j]) >> qc))
```

Al terminar el canal, cada muestra se multiplica por `2^des`.

## 9. Salida

Con `u` y `v` los canales 0 y 1:

| Base | Izquierda | Derecha |
|---:|---|---|
| 0 | `u` | `v` |
| 1, centro y diferencia | derecha + `v` | `u − (v >> 1)` |
| 2, izquierda y diferencia | `u` | `u − v` |
| 3, diferencia y derecha | `u + v` | `v` |

Se guardan los 16 o 24 bits bajos. El WAV se arma como en [FORMATO.md §12](FORMATO.md#12-pcm-y-wav).

## 10. Integridad

Cada unidad tiene su CRC, que también cubre su número: una unidad dañada o cambiada de lugar se detecta sin afectar a las demás. No hay un CRC del audio completo. Los lectores de este repositorio se detienen en la primera unidad inválida.

## 11. Qué está verificado

El lector en Python y `junco leer` dieron el mismo WAV, byte por byte, en **1.030 casos**: 560 de señales sintéticas y 470 de fragmentos de 4 a 18 segundos de 36 obras, con los perfiles `minimo`, `normal` y `fuerte`, más los dos compactos. Hay archivos de 16 y 24 bits, con y sin etiquetas. Se ejercieron unidades vacías, constantes y literales; uno y cuatro estados; las cuatro bases; hojas partidas en los dos primeros niveles; tramos con y sin bits aparte, en cero y con escape; los cuatro predictores fijos; las siete cantidades de puntas del cruce, en los dos sentidos; y filtros de 32 y 64 bits. El nivel 2 del árbol no aparece con `N = 2048`: las hojas de 512 ya no se parten. Los perfiles `rapido` y `medio` escriben el mismo formato y se prueban con el lector en C++.

`make probar-formato` repite la parte sintética. Con música: `python3 pruebas/formato.py . CARPETA_TEMPORAL CARPETA_CON_FLAC`.

## Anexo A. Tablas

Están en [UNIDADES-TABLAS.txt](UNIDADES-TABLAS.txt), una por renglón; `16x256` son 256 valores iguales a 16. `LARGO` y `DELTA` suman 2048. `ORDEN`, `Q0` a `Q47` y `P0` a `P31` suman 4096. El CRC-32 de los 8.192 valores de `P0` a `P31`, escritos en orden como `u16`, es `0xC4656E64`; el de los 4.080 de `Q0` a `Q47`, `0x7A974A92`.

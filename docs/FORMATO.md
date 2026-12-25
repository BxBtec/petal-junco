# Formato .petal compacto (PETAL v4)

> Junco escribe dos formatos con la extensión `.petal`. Éste es el **compacto**, de los perfiles `compacto` y `compacto-fuerte`. El de los demás perfiles, incluido el predeterminado, está en [UNIDADES.md](UNIDADES.md). Se distinguen por los cuatro primeros bytes.

Este documento alcanza para escribir un lector de los archivos `.petal` que producen los perfiles `compacto` y `compacto-fuerte` de Junco, sin mirar el código en C++. Es normativo: donde dice «inválido», el lector tiene que rechazar el archivo.

El lector [herramientas/lector_referencia.py](../herramientas/lector_referencia.py) sigue estos mismos apartados en Python puro. El [§16](#16-qué-está-verificado) dice qué partes se comprobaron contra el lector en C++ y cuáles se describen sólo por lectura del código. El [Anexo B](#anexo-b-ramas-que-no-se-emiten) enumera lo que el lector en C++ también acepta pero ningún perfil escribe.

## 1. Convenciones

- Todo entero de más de un byte es **little endian**. `u8`, `u16`, `u24` y `u32` no tienen signo; `i8`, `i16` e `i32` van en complemento a dos. `f32` es IEEE 754 binary32.
- `a >> b` sobre un entero con signo es aritmético: redondea hacia menos infinito.
- `a / b` entre enteros **trunca hacia cero**, como en C. Donde se necesita la división hacia abajo se dice.
- `s32(x)` son los 32 bits bajos de `x`, leídos como entero con signo. `s16`, `s18` y `s24`, igual con 16, 18 y 24 bits. El desborde nunca es un error salvo que se indique: se toma el resto.
- Los valores intermedios se calculan sin desborde. Con 64 bits con signo alcanza.
- `zigzag⁻¹(z) = (z >> 1) ^ −(z & 1)`: 0, 1, 2, 3… representan 0, −1, 1, −2…
- `bits(x)` es la cantidad de bits de un entero no negativo: `bits(0) = 0`, `bits(255) = 8`.
- `acotar(x, a, b)` es `min(max(x, a), b)`.
- **CRC-32** es el de zlib (polinomio reflejado `0xEDB88320`, valor inicial y máscara final `0xFFFFFFFF`).
- Un **flujo zlib** es el de RFC 1950, con cabecera y Adler-32. Tiene que terminar exactamente donde termina el campo que lo contiene.
- Un **par** es una muestra izquierda y una derecha del mismo instante. `n` es la cantidad de pares, de la obra o del grupo según el contexto.

## 2. Estructura general

```
cabecera            28 bytes
CRC de cabecera      4 bytes
metadatos            0 a 16 MiB     (§11)
grupo 0 … grupo k                   (§4), de 262.144 pares; el último puede ser más corto
etiquetas            opcional       (§13)
```

No hay índice ni relleno. La cantidad de grupos es `⌈n / 262144⌉`.

Para reconstruir cada grupo, en este orden:

1. Decodificar los residuos (§5).
2. Deshacer la predicción adaptativa (§6).
3. Deshacer el cruce estéreo y la predicción lineal, bloque por bloque (§7).
4. Unir las octavas (§8).
5. Restituir los bits comunes y pasar de centro y diferencia a izquierda y derecha (§9).
6. Sumar las repeticiones (§10).
7. Restaurar las amplitudes originales (§11).
8. Empaquetar el PCM y acumular su CRC (§12).

Los pasos 1 a 5 dependen sólo del grupo. El paso 6 usa la salida del propio paso 6 en cualquier punto anterior de la obra. El paso 7 es secuencial sólo con la rejilla (§11.3).

## 3. Cabecera

| Byte | Tipo | Campo |
|---:|---|---|
| 0 | u32 | Marca `0x41544550`: los bytes `PETA` |
| 4 | u32 | Versión `0x0000044C`: los bytes `4C 04 00 00` |
| 8 | u32 | Muestras por segundo, de 8000 a 384.000 |
| 12 | u32 | `n`, pares de la obra, de 1 a 715.827.876 |
| 16 | u32 | CRC-32 de todo el PCM de salida (§12) |
| 20 | u32 | Indicadores |
| 24 | u32 | Largo de los metadatos, hasta 16.777.216 |
| 28 | u32 | CRC-32 de los bytes 0 a 27 seguidos de los metadatos |
| 32 | | Metadatos |

Siempre hay dos canales.

**Indicadores:**

| Valor | Significado |
|---:|---|
| 1, 2, 8 | Tipo de metadatos de amplitud, ver la tabla siguiente |
| 4 | El PCM es de 16 bits. Si falta, es de 24 |
| 32 | Al menos un grupo lleva repeticiones y cambia el envoltorio (§4.1) |
| 16, 64 | Variantes que no se emiten (Anexo B) |

Sin contar el bit 32, los únicos valores válidos son:

| Valor | PCM | Metadatos |
|---:|---|---|
| 0 | 24 | Ninguno |
| 4 | 16 | Ninguno |
| 1 | 24 | Mapa de cuartos (§11.2) |
| 2 | 24 | Rejilla (§11.3) |
| 6 | 16 | Rejilla (§11.3) |
| 3 | 24 | Alfabeto (§11.4) |
| 8 | 24 | Afín (§11.5) |
| 12 | 16 | Densidad (§11.6) |

El largo de los metadatos es cero si y sólo si el tipo es «ninguno».

En adelante, `paso` es 4 con PCM de 16 bits y 6 con PCM de 24: los bytes de un par.

## 4. Grupos

### 4.1 Envoltorio

Sin el indicador 32:

```
u32 largo | u32 CRC-32 de la carga | carga
```

Con el indicador 32, cada grupo empieza con un u32 `w`. Si el bit 31 de `w` está en uno, primero viene una tabla de repeticiones (§10) y después el grupo:

```
u32 w = 0x80000000 + largo de la tabla | u32 CRC-32 de la tabla | tabla
u32 largo | u32 CRC-32 de la carga | carga
```

Si el bit 31 está en cero, `w` ya es el `largo` de la carga y ese grupo no tiene repeticiones.

El largo de la tabla va de 1 a 53.249 bytes. El de la carga, de 8 a `6·n + 4`, con `n` los pares del grupo.

### 4.2 Grupo literal

Si el primer u32 de la carga es **0**, siguen los pares sin comprimir, en el formato del §12. El largo de la carga tiene que ser exactamente `paso·n + 4`. Estos pares son la salida del paso 5: todavía se les aplican las repeticiones, si hay, y la restauración de amplitudes.

### 4.3 Grupo comprimido

El largo de la carga es múltiplo de 4. La carga se lee como palabras u32: `w[0]`, `w[1]`…

```
w[0]          control
w[1]          extensión
w[2]          escala común, sólo si está el bit 512 del control
…             parámetros de los bloques (§7), hasta w[nw − 1]
w[nw] …       flujo de residuos (§5), hasta el final de la carga
```

**Control:**

| Bits | Campo | Valores que se emiten |
|---|---|---|
| 0 a 3 | Profundidad de octavas (§8) | 6 si `n ≥ 8192`; 0 si no |
| 4 | Octavas en cascada | 1 |
| 5 y 6 | Base estéreo (§7.7 y §9) | 1; 0 en algunos grupos de 24 bits |
| 7 | Duración | 0 |
| 8 | Bloques con árbol (§7.2) | 1 |
| 9 | Hay escala común (§9) | 0 o 1 |
| 10 a 15 | | 0 |
| 16 a 31 | `nw`, palabras de parámetros incluido el control | más de 2 y menos que las palabras de la carga |

**Extensión:**

| Bits | Campo | Valores que se emiten |
|---|---|---|
| 0 a 7 | Filtro de octavas (§8) | 104 con PCM de 16 bits; 16 con PCM de 24 |
| 8 a 15 | Modo de la predicción adaptativa (§6) | 0 y 2 a 10 |
| 16 a 31 | Codificación de residuos | 8 (flujo TA2) |

La extensión lleva el filtro aunque la profundidad sea 0. Los otros valores son inválidos o están en el Anexo B. Un lector acotado a este documento tiene que rechazarlos.

**Escala común:** `a = w[2] & 31`, `b = (w[2] >> 5) & 31`. Los bits 10 a 31 son cero, `a` y `b` no pasan de 23 y la base tiene que ser 1.

### 4.4 Disposición de los residuos

El grupo se corta en **bloques** de 4096 pares; el último puede ser más corto. El flujo entrega `2n` enteros `i32`. El bloque que empieza en el par `i` y tiene `m` pares ocupa las posiciones `2i` a `2i + 2m − 1`: primero los `m` residuos del canal 0 y después los `m` del canal 1.

## 5. Residuos: flujo TA2

Es un codificador rANS con cuatro estados. Un solo flujo cubre todo el grupo. Sea `M = 2n` y `cola = M mod 16`.

```
palabra 0        0x54413200 + escala inicial (bits 0 a 7)
palabras 1 a 8   cuatro estados u64, la mitad baja primero
palabras …       flujo de renormalización, bits bajos, escapes y literales
al final         `cola` palabras i32: los últimos residuos, sin comprimir
```

El flujo tiene al menos `9 + cola` palabras. Cada estado inicial está en `[2³¹, 2⁶³)`. Si `M < 16` la escala inicial tiene que ser 0. Las palabras se consumen hacia adelante con un único cursor `p`, que empieza en 9 y no puede pasar del comienzo de la cola.

### 5.1 Sacar un símbolo

Una tabla da a cada símbolo una frecuencia; las frecuencias suman `2^P`. Los símbolos se ubican uno detrás del otro, en orden creciente: `comienzo(s)` es la suma de las frecuencias anteriores.

```
sacar(estado x, tabla, P):
    ranura = x & (2^P − 1)
    s      = el símbolo con comienzo(s) ≤ ranura < comienzo(s) + frec(s)
    x      = (x >> P)·frec(s) + ranura − comienzo(s)
    si x < 2³¹:  x = x·2³² + palabra[p];  p += 1
```

Las tablas LARGO y DELTA (Anexo A) tienen `P = 11` y usan siempre el estado 0.

### 5.2 Tramos

```
escala = la inicial
mientras falten residuos (de los M − cola primeros):
    m = 16 << sacar(estado 0, LARGO)          16, 32, … 1024; no más que los que faltan
    leer m residuos con `escala`
    si todavía faltan residuos:
        escala = (escala + sacar(estado 0, DELTA)) mod 256
```

Un tramo puede cruzar límites de bloque y de canal.

Al terminar, los cuatro estados tienen que valer exactamente `2³¹` y `p` tiene que haber llegado al comienzo de la cola.

### 5.3 Escala

- **126**: los `m` residuos valen 0. No se lee nada.
- **127**: siguen `m` palabras `i32` con los residuos.
- Otro valor: sea `s = escala & 127`. Si `s > 100`, es inválido. Si no:

```
fila = 16·(escala >> 7) + (s si s < 12; si no 12 + (s & 3))
k    = (0 si s < 8; si no (s − 8) >> 2) − ESTRECHAR[fila]
r    = k si k < 10; si no 0
```

`fila` elige una de las 32 tablas de parejas del Anexo A, con `P = 12`. `k` es la cantidad de bits bajos de cada residuo que van sin modelar. Con las tablas del Anexo A, `k` va de 0 a 22.

El tramo se lee en porciones de `t = min(128, m)` residuos. Como `m` es una potencia de dos, siempre entra una cantidad entera de porciones. Cada porción tiene: si `k ≥ 10`, los bits bajos (§5.5); y después `t/2` parejas (§5.4).

### 5.4 Parejas

La pareja número `i` de la porción (desde 0) usa el estado `x = estado[i mod 4]` y da dos residuos seguidos:

```
bajos = x & (2^(2r) − 1)
x     = x >> 2r
q     = sacar(x, PAREJAS[fila], 12)          renormaliza x como en §5.1
si q = 255:   e = palabra[p];  p += 1;  u = e & 65535;  v = e >> 16
si no:        u = q & 15;  v = q >> 4
z₀ = (u << r) | (bajos & (2^r − 1))
z₁ = (v << r) | (bajos >> r)
```

La palabra de renormalización se lee antes que la del escape.

Si `k ≥ 10`, después `z = s32((z << k) | bits bajos de esa posición)`, tratado como u32. El residuo es `zigzag⁻¹(z)`.

### 5.5 Bits bajos aparte

Sólo con `k ≥ 10`. Ocupan `⌈t·k / 32⌉` palabras, antes de las parejas de la porción.

- **`t = 128`**: son `4k` palabras en cuatro columnas entrelazadas. La columna `c` (0 a 3) está formada por las palabras `p + 4j + c`, con `j` de 0 a `k − 1`, y contiene los valores de las posiciones `4i + c`, con `i` de 0 a 31. Dentro de una columna los valores de `k` bits van uno tras otro, desde el bit menos significativo de la primera palabra.
- **`t < 128`**: los `t` valores van uno tras otro, también desde el bit menos significativo. Los bits que sobran en la última palabra tienen que ser cero.

## 6. Predicción adaptativa

Corrige los residuos con pesos que el lector calcula sobre lo ya reconstruido; no se guardan. Trabaja en cada bloque por separado, sobre `a` (residuos del canal 0) y `b` (canal 1), y los modifica en el lugar. Todo el estado empieza de cero en cada bloque.

### 6.1 Operaciones

```
esc(x)          = acotar(x, −2²², 2²²)
corregir(x, p)  = s32(x + ((p + 2048) >> 12))
```

### 6.2 Cruce adaptativo ⟨W, F, G⟩

```
xx = yy = xy = 0;  q = 0;  revés = falso
para cada tramo de W muestras del bloque (el último puede ser más corto):
    si q ≠ 0, para cada posición j del tramo:
        si revés:  a[j] = corregir(a[j], q·b[j])
        si no:     b[j] = corregir(b[j], q·a[j])
    con los valores ya corregidos del tramo:
        xx += Σ esc(a)²        − (xx >> F)
        yy += Σ esc(b)²        − (yy >> F)
        xy += Σ esc(a)·esc(b)  − (xy >> F)
    revés = xx < yy
    d = max(0, bits(xx | yy) − 24)
    A = max(xx, yy) >> d;  B = min(xx, yy) >> d;  C = xy >> d
    q = 0
    si B ≠ 0 y C·C·G > A·B:
        q = C·4096 / A − B·4096 / (G·C)
```

En las tres sumas, el valor desplazado es el anterior a la actualización. Las dos divisiones truncan hacia cero por separado.

### 6.3 Regresión

Se aplica a un canal `x` de un bloque, en tramos de 32. Las muestras anteriores al bloque valen 0.

```
xx = x1 = x2 = 0;  q1 = q2 = 0
para cada tramo:
    para cada j del tramo, en orden:
        si q1 ≠ 0 o q2 ≠ 0:  x[j] = corregir(x[j], q1·x[j−1] + q2·x[j−2])
    xx += Σ esc(x[j])²             − (xx >> 2)
    x1 += Σ esc(x[j])·esc(x[j−1])  − (x1 >> 2)
    x2 += Σ esc(x[j])·esc(x[j−2])  − (x2 >> 2)
    d = max(0, bits(xx) − 22)
    A = xx >> d;  B = acotar(x1 >> d, −A, A);  C = acotar(x2 >> d, −A, A)
    q1 = q2 = 0
    si A ≠ 0:
        den = A·A − B·B;  num = C·A − B·B
        si den > A·A / 32:
            c = acotar(num·4096 / den, −4095, 4095)
            si c·c·128 > 4096²:  q2 = c − 4096² / (128·c)
        si B·B·128 > A·A:
            q1 = B·(4096 − q2) / A − A·4096 / (128·B)
```

`x[j−1]` y `x[j−2]` son valores ya corregidos y cruzan los límites de tramo.

### 6.4 Regresión selectiva

Se aplica a un rango de bloques, agrupados de a tres desde el comienzo del rango; el último puede tener uno o dos. Para cada canal de cada bloque se calcula un indicio con sus primeras 32 muestras, que la regresión nunca modifica:

```
indicio(x):
    a = Σ esc(x[i])²;  b = Σ esc(x[i])·esc(x[i−1]);  c = Σ esc(x[i])·esc(x[i−2])     i de 2 a 31
    si a < 120:  0
    d = max(0, bits(a) − 22)
    a = a >> d;  b = acotar(b >> d, −a, a);  c = acotar(c >> d, −a, a)
    min(1024, (b·b + c·c)·1024 / (a·a))
```

No se cuentan los bloques de menos de 32 pares. Sea `k` la cantidad de indicios del trío, dos por bloque contado. Si `k > 0` y la suma de los indicios es al menos `110·k`, la regresión se aplica a los dos canales de los bloques del trío; si no, a ninguno. Un bloque de menos de 32 pares recibe el mismo trato que su trío, sin efecto: el primer tramo no se corrige nunca.

### 6.5 Modos

Sea `h = 0` si `n < 8192` y `h = min(n, (⌈n/2⌉ + 2047) & ~4095)` si no, donde `& ~4095` baja al múltiplo de 4096. `[h, n)` contiene la octava más aguda.

| Modo | Primero, en todos los bloques | Después |
|---:|---|---|
| 0 | | |
| 2 | Cruce ⟨32, 2, 128⟩ | Regresión en `[h, n)` |
| 3 | | Regresión selectiva en `[0, n)` |
| 4 | Cruce ⟨32, 2, 128⟩ | Regresión selectiva en `[h, n)` |
| 5 | Cruce ⟨32, 2, 128⟩ | |
| 6 | Cruce ⟨32, 2, 128⟩ | Regresión en `[0, n)` |
| 7 | Cruce ⟨16, 1, 16⟩ | |
| 8 | Cruce ⟨16, 1, 16⟩ | Regresión selectiva en `[h, n)` |
| 9 | Cruce ⟨16, 1, 16⟩ | Regresión selectiva en `[0, n)` |
| 10 | Cruce ⟨16, 1, 8⟩ | |

## 7. Bloques de predicción lineal

### 7.1 Parámetros

Los parámetros de los bloques se guardan en orden, como una secuencia de bits: del menos significativo al más significativo de cada palabra. Cada bloque empieza en una palabra nueva. Por bloque hay:

```
árbol del canal 0 | árbol del canal 1 | cruce estéreo | relleno hasta completar la palabra
```

Después del último bloque el cursor tiene que quedar exactamente en `w[nw]`. El relleno se escribe con ceros, pero el lector en C++ no lo revisa.

### 7.2 Árbol

El árbol divide las `m` muestras del canal en tramos, cada uno con su filtro.

```
nodo(m):
    si m > 512:
        si leer(1) = 1:  nodo(m div 2);  nodo(m − m div 2);  listo
    leer un filtro (§7.3) que vale para las m muestras
```

Con 512 muestras o menos no hay bit de división.

### 7.3 Filtro

```
orden = leer(8)                        hasta 96; los perfiles escriben hasta 48
para j de 0 a orden − 1:
    si j < 3:  q[j] = i8 de leer(8)    −128 es inválido
    si no:     c = cantidad de bits 0 antes del primer 1, hasta 7; consumir también el 1
               q[j] = zigzag⁻¹(2^c + leer(c) − 1)
```

### 7.4 De índices a coeficientes

```
reflexión(q):
    h = |q|
    b = (32 − h mod 16) << (16 − h div 16)          si h < 80
        (16 − h mod 8)  << (12 − (h − 80) div 8)    si h ≥ 80
    v = 2²¹ − b, con el signo de q                  reflexión(0) = 0

para k de 0 a orden − 1:
    c = reflexión(q[k])
    nuevo[i] = a[i] − ((c·a[k−1−i] + 2²⁰) >> 21)    para i de 0 a k − 1, con los a anteriores
    a = nuevo;  a[k] = c
```

Todos los `a[i]` tienen que entrar en i32; si no, el archivo es inválido.

### 7.5 Cruce estéreo

```
modo = leer(3)                         0 a 3
si modo ≠ 0:
    s = leer(5);  P = 1, 5 o 13 según el modo;  P veces: f[j] = i8 de leer(8)
```

Se deshace antes de la síntesis, con los residuos `e₀` y `e₁` del bloque completo, de `m` muestras. Con `c = P div 2`, para `i` de `c` a `m − c − 1`:

```
e₁[i] = s32(e₁[i] + ((Σ f[j]·e₀[i + j − c] + ((1 << s) >> 1)) >> s))        j de 0 a P − 1
```

Las muestras de los bordes no se tocan. Si `m < P` no se toca ninguna.

### 7.6 Síntesis

Para cada canal, muestra por muestra, con el filtro del tramo que corresponda:

```
x[t] = s32(e[t] + ((Σ a[j]·x[t − 1 − j] + 2²⁰) >> 21))                      j de 0 a orden − 1
```

La historia sigue de un tramo a otro y de un bloque a otro. Al empezar el grupo vale 0. Con orden 0, `x[t] = e[t]`.

### 7.7 Base 0

Si la base es 0, los canales de cada bloque son centro y diferencia y se convierten **antes** de las octavas, con la fórmula del §9. La síntesis de los bloques siguientes sigue usando la historia sin convertir. Con base 1 la conversión se hace después de las octavas.

## 8. Octavas

Sólo si la profundidad no es 0. Antes de empezar, todos los valores tienen que entrar en 24 bits con signo; si no, el archivo es inválido.

Cada canal del grupo tiene la banda más grave al comienzo:

```
unir(x, n, profundidad):
    si profundidad = 0 o n < 2:  devolver x
    A = n − n div 2;  B = n div 2
    bajo = unir(x[0 … A−1], A, profundidad − 1);  alto = x[A … n−1]
    bajo[i] −= filtro del alto, con p = i − 1          primero todos los bajos
    alto[i] += filtro del bajo ya corregido, con p = i
    devolver bajo[0], alto[0], bajo[1], alto[1], …
```

El filtro tiene ocho coeficientes simétricos y repite el valor del extremo cuando se sale de la banda:

```
S(origen, p) = Σ C[j]·(origen[p − j] + origen[p + j + 1])       j de 0 a 7
               con cada índice acotado a [0, largo − 1]
```

Para `p = −1`, los índices son `−1 − j` y `j`.

| | Filtro 104 (PCM de 16 bits) | Filtro 16 (PCM de 24 bits) |
|---|---|---|
| `C` | 5164, −1590, 812, −451, 245, −122, 48, −10 | 42014865, −12243580, 5574777, −2580604, 1076434, −366998, 86199, −6661 |
| `f` | 13 | 26 |
| Resultado | `s18` | `s24` |

```
bajo[i] = sNN(bajo[i] − ((S(alto, i − 1) + 2^f) >> (f + 1)))
alto[i] = sNN(alto[i] + ((S(bajo, i) + 2^(f−1)) >> f))
```

El resto a 18 o 24 bits es parte del formato. `S` del filtro 16 no entra en 32 bits.

## 9. Escala común, centro y diferencia

Con base 1, sobre todo el grupo y después de las octavas. Los canales se llaman ahora `m` (centro, canal 0) y `d` (diferencia, canal 1).

```
si hay escala común:  m = s32(m << a);  d = s32(d << b)
R = s32(m − (d >> 1))
L = s32(R + d)
```

## 10. Repeticiones

Un grupo puede predecirse con pasajes anteriores de la obra. En este apartado las posiciones `t` son absolutas, en pares desde el comienzo de la obra, y `L` y `R` son las señales **después** de sumar las repeticiones y **antes** de restaurar las amplitudes (§11). Las referencias alcanzan cualquier punto anterior, incluso del mismo grupo.

### 10.1 Tabla

El primer byte es de control y el resto, los enlaces.

| Bits | Campo | Valores que se emiten |
|---|---|---|
| 0 a 3 | Ventana `V`: 0 → 1024, 1 → 512, 2 → 256, 3 → 2048, 4 → 4096, 5 → 8192 pares. Más de 5 es inválido | 3 y 4 |
| 4 y 5 | Fundido `F`: 0 → 0, 1 → 16, 2 → 64, 3 → 256 pares | 2 |
| 6 | Reconstrucción exacta | 1 |
| 7 | 1: los enlaces van sin comprimir. 0: son un flujo zlib de 1 a 53.248 bytes descomprimidos | 0 y 1 |

### 10.2 Enlaces

El grupo se divide en ventanas de `V` pares; la última puede ser más corta. Cada ventana tiene dos enlaces: primero el del centro y después el de la diferencia.

```
u8  c               k = c & 7, términos, 0 a 5;  bit 3: pesos iguales;  c ≥ 16 es inválido
k veces:
    u24 demora      de 1 a la posición absoluta donde empieza la ventana
    i16 peso        de −8191 a 8191, con 12 bits de fracción
```

Con pesos iguales, que exige `k ≥ 2`, sólo el primer término lleva peso y los demás lo copian. Los enlaces tienen que consumirse por completo.

### 10.3 Predicción

Para un enlace y una posición `t`, con `y = L + R` si es el del centro e `y = L − R` si es el de la diferencia:

```
X = Σ peso·y[t − demora];   p = |Σ peso|
si p ≠ 2048 y |p − 2048| ≤ 4:   X = X·2048 / p              trunca hacia cero
```

Un enlace sin términos da 0. Sea `u` la posición dentro de la ventana. Si `u < F`, se mezcla con los enlaces de la ventana anterior del mismo grupo, evaluados también en `t`. En la primera ventana del grupo los enlaces anteriores no tienen términos.

```
si u < F:   X = X_actual·(u + 1) + X_anterior·(F − 1 − u);   h = 12 + log₂ F
si no:      X = X_actual;                                    h = 12
```

### 10.4 Suma

Con `C` y `D` los valores `X` del centro y de la diferencia, y `l`, `r` la salida del §9 o del §4.2:

```
L[t] = sNN(l + ((C + D + 2^(h−1)) >> h))
R[t] = sNN(r + ((C − D + 2^(h−1)) >> h))                    NN = bits del PCM, 16 o 24
```

Se avanza muestra por muestra, porque una demora puede ser menor que la ventana. Un grupo sin tabla de repeticiones entra en `L` y `R` sin cambios.

## 11. Metadatos de amplitud

Algunas obras usan sólo parte de los niveles posibles, por ejemplo porque se les subió el volumen después de cuantizar. En ese caso el audio codificado es una versión más compacta y los metadatos dicen cómo volver. La restauración es la última transformación y no afecta las referencias del §10.

### 11.1 Elementos comunes

- **Entero variable:** 7 bits por byte, el grupo menos significativo primero; el bit 7 indica que sigue otro byte.
- **Mapa de bits:** el bit `i` está en el byte `i div 8`, posición `i mod 8` (0 es la menos significativa).

Los mapas de los §11.2 y §11.4 tienen 4.194.304 bytes: 2²⁴ bits para el canal izquierdo y 2²⁴ para el derecho. El bit `i` de un canal dice si aparece el nivel `i − 2²³`. Se recorren en **casillas** de 4096 niveles; dentro de la casilla `j`, los niveles presentes se toman en orden creciente y `o` es la posición, de 0 a 4095.

### 11.2 Mapa de cuartos (indicador 1)

```
⌈n / 4096⌉ bytes de máscara, cada uno 0 o 1 | flujo zlib del mapa de bits
```

La obra se divide en bloques de 4096 pares desde el comienzo. Si la máscara de un bloque es 0, no se modifica. Si es 1, cada valor `y` tiene que estar en `[−2²¹, 2²¹)` y se reemplaza según la tabla de su canal. En cada casilla, con `total` niveles presentes (más de 1024 es inválido):

```
previo = −1;  faltan = total
para cada nivel presente o:
    previo = min(max((o + 2) div 4, previo + 1), 1024 − faltan);  faltan −= 1
    tabla[1024·j + previo − 2²¹] = 4096·j + o − 2²³
```

Un valor sin entrada se convierte en `4·y`.

### 11.3 Rejilla (indicadores 2 y 6)

La obra es otra más chica, multiplicada por una o dos ganancias, con algunas excepciones.

| Byte | Tipo | Campo |
|---:|---|---|
| 0 | u32 | Marca `0x31304750`: `PG01` |
| 4 | u32 | `n`, igual al de la cabecera y no mayor que 500.000.000 |
| 8 | f32, f32, u8 | Canal izquierdo: ganancias `a` y `b`, y `piso`, 0 o 1 |
| 17 | f32, f32, u8 | Canal derecho |
| 26 | u32 | CRC-32 de los bytes 0 a 25 |
| 30 | | Flujo zlib con las excepciones |

`a` y `b` están en `[1, 32]` y su producto no pasa de 32.

Para cada bloque de 4096 pares de la obra, en orden, con `m` pares:

```
k = entero variable, de hasta 3 bytes;  k ≤ 2m + 1
si k = 0:  el bloque no cambia
si no:
    cada valor tiene que entrar en 24 bits con signo
    cada valor del canal c pasa por escalar(x, a);  y si b ≠ 1, después por escalar(x, b)
    pos = −1;  k − 1 veces:
        w = entero variable, de hasta 3 bytes
        pos += 1 + (w >> 2);   pos < 2m
        e = 1 si (w & 2) = 0;  si no, el byte siguiente + 2
        si (w & 1):  e = −e
        sumar e a la muestra pos del bloque, contando L₀, R₀, L₁, R₁, …
```

`escalar(x, g)` es el producto en binary32, con redondeo al par, llevado a entero: hacia abajo si `piso = 1`, y al más cercano con empates al par si `piso = 0`. Con enteros:

```
mant = (bits de g & 0x7FFFFF) | 0x800000;   s = 150 − (bits de g >> 23)
P = |x|·mant, redondeado a 24 bits significativos, con los empates al par
resultado = ±P / 2^s, redondeado según `piso`
```

El flujo se consume por completo al terminar la obra.

### 11.4 Alfabeto (indicador 3)

```
u32 marca 0x31304152 (RA01) | u32 ancho izquierdo | u32 ancho derecho | flujo zlib del mapa de bits
```

Cada ancho va de 0 a 3640. Con ancho 0 el canal no se modifica. Si no, en cada casilla con `total` niveles presentes (más que `ancho` es inválido):

```
previo = −1;  faltan = total
para cada nivel presente o:
    previo = min(max((o·ancho + 2048) div 4096, previo + 1), ancho − faltan);  faltan −= 1
    tabla[(j − 2048)·ancho + previo] = 4096·j + o − 2²³
```

Cada valor tiene que estar en `[−2048·ancho, 2048·ancho)`. Uno sin entrada se convierte en 0.

### 11.5 Afín (indicador 8)

La obra es una secuencia de índices enteros que pasó por tres ganancias, truncando cada vez. Los metadatos son un u32 con el largo descomprimido, mayor que 36 y no mayor que `n div 4 + 4`, y un flujo zlib con:

```
u32 marca 0x31304150 (PA01) | u32 n, no mayor que 500.000.000
f32 g | f32 h | f32 k | f32 fase izquierda | f32 fase derecha
u32 periodo, de 1 a 256 | `periodo` bytes de máscara, 0 o 1, con al menos un 1
canal izquierdo | canal derecho
u32 CRC-32 de todo lo anterior
```

Cada canal:

```
u32 límite, de 1 a 8.388.608
u32 largo en bytes | niveles adicionales
u32 largo en bytes | excepciones
```

Condiciones: `1 ≤ g ≤ 32`, `0,5 ≤ h ≤ 1`, `1 ≤ k ≤ 8`, `1,1 ≤ g·h·k ≤ 32` y las fases en `[−1, 1]`.

**Niveles.** La lista del canal son los enteros `u` de `−límite` a `límite`, en orden creciente, que cumplen `máscara[u mod periodo] = 1` (resto no negativo) o figuran como adicionales. Los adicionales son enteros variables de hasta 5 bytes: cada uno es cuántas posiciones se saltean desde el anterior, y el primero se cuenta desde `−límite`. Un nivel adicional que ya está en la máscara es inválido.

**Valor de un nivel.** Cada operación se redondea a binary32, al par en los empates:

```
v = truncar((u + fase)·g);   v = truncar(v·h);   valor = truncar(v·k)
```

Se redondean la suma y el producto por separado: no sirve una multiplicación con suma fusionada.

**Restauración.** Sea `cero` la cantidad de niveles negativos de la lista. El valor codificado `x` se reemplaza por el valor del nivel número `x + cero`; fuera de la lista es inválido.

**Excepciones.** Son pares de enteros variables de hasta 5 bytes: cuántas posiciones se saltean desde la excepción anterior, contadas en pares de la obra, y `e`, de 1 a 2048. Se suma `e div 2` si `e` es par y `−((e + 1) div 2)` si es impar.

### 11.6 Densidad (indicador 12)

```
u32 marca 0x31364150 (PA61) | u32 pendiente izquierda | u32 pendiente derecha | flujo zlib de 16.384 bytes
```

El flujo es un mapa de 65.536 bits por canal; el bit `i` dice si aparece el nivel `i − 32768`. Las pendientes van de 1 a 65.536. En cada canal se procesan por separado los niveles no negativos, con `j = nivel`, y los negativos, con `j = −1 − nivel`, siempre con `j` creciente:

```
previo = −1
para cada j presente:
    previo = max(previo + 1, (j·pendiente + 32768) >> 16);   previo > j es inválido
    no negativos:  tabla[previo] = j
    negativos:     tabla[−1 − previo] = −1 − j
```

Un valor sin entrada es inválido.

## 12. PCM y WAV

La salida son `n` pares intercalados, izquierda y derecha, en enteros con signo de 2 o 3 bytes, little endian. Se guardan los 16 o 24 bits bajos de cada valor. El CRC-32 de todos esos bytes tiene que coincidir con el de la cabecera.

`junco leer` antepone una cabecera WAV de 44 bytes: `RIFF`, u32 `36 + paso·n`, `WAVE`, `fmt `, u32 16, u16 1, u16 2, u32 muestras por segundo, u32 `paso` por muestras por segundo, u16 `paso`, u16 bits, `data`, u32 `paso·n`. Los otros bloques del WAV de origen no se conservan.

## 13. Etiquetas

Si el archivo termina con el último grupo, no hay etiquetas. Si sobra algo, tiene que ser exactamente:

```
u32 marca 0x4741544A (JTAG) | u32 versión = 1 | u32 largo, hasta 16.777.216
entradas, `largo` bytes
u32 CRC-32 de todo lo anterior, desde la marca
```

Cada entrada es `u16 largo de clave | u32 largo de valor | clave | valor`. La clave no puede estar vacía y usa bytes de `0x20` a `0x7D`, sin `=` ni minúsculas. Las claves siguen los usos de Vorbis: `TITLE`, `ARTIST`, `ALBUM`. Los valores son texto UTF-8, salvo `COVER`, que contiene el archivo de imagen de la tapa. Un lector no tiene que validar el contenido de los valores.

Cualquier otro dato después del último grupo hace inválido el archivo.

## 14. Límites y rechazos

| Límite | Valor |
|---|---:|
| Muestras por segundo | 8000 a 384.000 |
| Pares | 1 a 715.827.876 |
| Metadatos de amplitud | 16 MiB |
| Etiquetas | 16 MiB |
| Pares por grupo | 262.144 |
| Pares por bloque | 4096 |
| Tabla de repeticiones | 53.249 bytes |
| Enlaces descomprimidos | 53.248 bytes |
| Mapas de bits descomprimidos | 4 MiB, o 16 KiB el de densidad |

Un lector tiene que rechazar, además de lo que cada apartado llama inválido:

- marca, versión o indicadores desconocidos;
- cualquier CRC que no coincida, incluido el del PCM;
- un archivo que se corta antes de lo que indican sus largos, o con datos sobrantes;
- un flujo zlib dañado, más largo o más corto que lo indicado;
- estados rANS finales distintos de `2³¹`, o palabras del flujo sin consumir;
- los valores del Anexo B que no implemente.

Conviene verificar cada largo contra lo que queda del archivo antes de reservar memoria. El flujo de excepciones de la rejilla no declara su tamaño: hay que descomprimirlo de a partes, o acotarlo a 3 bytes por bloque más 4 por muestra.

El CRC del PCM recién se conoce al final. Un reproductor que entrega audio antes confía en el CRC de cada grupo.

## 15. Versiones y compatibilidad

- La marca y la versión no cambiaron entre `petal` G19.1, Junco 1.2 y este repositorio.
- Un archivo **sin etiquetas** lo abren también esos lectores anteriores.
- Un archivo **con etiquetas** no: lo rechazan porque tiene datos después del último grupo. Quitar las etiquetas, con `junco etiquetar archivo.petal`, lo vuelve compatible.

Se comprobó con el ejecutable `petal` incluido en Junco 1.2 y archivos de este repositorio: leyó idénticos 263 de 263 sin etiquetas y rechazó 42 de 42 con etiquetas.

El formato no tiene campos reservados que se puedan ignorar. Un lector que encuentra un valor desconocido se detiene.

## 16. Qué está verificado

El lector de referencia y `junco leer` dieron el mismo WAV, byte por byte, en **414 archivos**: 190 de fragmentos de 4 a 18 segundos tomados de 36 archivos de música de nueve géneros, a 44,1, 48, 96 y 192 kHz, y 224 de señales sintéticas de 1 par a 25 segundos. Aparte, coincidieron tres obras de 73 a 131 segundos con los dos perfiles. Hay archivos de 16 y 24 bits, de los dos perfiles, con y sin etiquetas. Para repetirlo: `python3 pruebas/formato.py . CARPETA_TEMPORAL [CARPETA_CON_FLAC]`; sin música corre sólo las señales sintéticas.

Se ejercieron, y coincidieron:

| Apartado | Ramas |
|---|---|
| §3 | Los ocho valores de indicadores sin el bit 32; el bit 32 con los tipos 0, 2 y 12 |
| §4 | Grupo literal y comprimido, bases 0 y 1, profundidades 0 y 6, escala común |
| §5 | Los siete largos de tramo; filas 7 a 15 y 18 a 31; todos los `k`, de 0 a 22; ceros, literales, escape, cola y las dos formas de bits bajos |
| §6 | Los modos 0 y 2 a 10, el cruce en los dos sentidos, tríos elegidos y no elegidos |
| §7 | Órdenes 0 a 48, árboles con y sin división, cruce estéreo 0 a 3 |
| §8 | Los dos filtros, con cantidades de pares pares e impares |
| §10 | Ventanas de 2048 y 4096, fundido de 64, enlaces de 0 a 5 términos, pesos iguales, tabla con y sin zlib |
| §11 | Los cinco tipos: máscara 0 y 1; rejilla de una y dos ganancias, con y sin piso, con bloques directos y excepciones cortas y largas; alfabeto en uno y dos canales; afín con periodo 1 y mayor, niveles adicionales y excepciones; densidad con pendiente igual y menor que 65.536 |
| §13 | Con etiquetas, incluida una entrada `COVER`, y sin ellas |

Algunas se vieron en pocos archivos: el modo 6, en tres; la tabla de repeticiones sin comprimir, en uno; la fila 7, en dos; el mapa de cuartos sólo en señales sintéticas.

**Descriptas por lectura del código, sin ninguna prueba que las ejerza:**

- §5.3: las filas 0 a 6, 16 y 17. Usan la misma tabla uniforme que la 7 y la 8, que sí se ejercieron.
- §7.3: órdenes de 49 a 96. Los perfiles no los escriben.
- §10: el bit 32 combinado con los indicadores 1, 3 y 8.
- §10.1: ventanas de 256, 512, 1024 y 8192 y fundidos de 0, 16 y 256. Los perfiles no los escriben.
- §11.2 y §11.4: valores sin entrada en la tabla. Un escritor correcto no los produce.
- §3 y §11: obras de más de 131 segundos. Los límites de tamaño salen del código.

También se compararon 660 archivos dañados a propósito, muchos con los CRC recalculados para llegar a las validaciones internas. Los dos lectores coincidieron en aceptar o rechazar en todos salvo uno, que por el daño había quedado usando una rama del Anexo B.

Para repetir la comparación con cualquier WAV estéreo de 16 o 24 bits:

```sh
make
python3 herramientas/lector_referencia.py --verificar construido/junco obra.wav otra.wav
```

Imprime el resultado de cada perfil, con y sin etiquetas, y cuántas veces se ejerció cada rama. Conviene usar fragmentos: el lector tarda entre 12 y 30 segundos en obras de 73 a 131 segundos (Apple Silicon), y la verificación lee cada WAV cuatro veces.

## Anexo A. Tablas

Este bloque es idéntico al que incluye el lector de referencia. Los originales están en `codec/nucleo/ruta/silbo/tallo_frecuencias.hpp`.

- Las líneas `0` a `31` son las tablas de parejas (`P = 12`). `|` separa 16 grupos: el grupo es `v` y la posición dentro del grupo es `u`, así que el símbolo es `16·v + u`. Los ceros al final de cada grupo se omiten. `= M` indica que la tabla es igual a la de la línea `M`. El símbolo 255 es el escape.
- `LARGO` tiene 7 frecuencias y `DELTA` 256, las dos con `P = 11`.
- `ESTRECHAR` tiene un valor por fila.

Para controlar la copia: cada tabla de parejas suma 4096, `LARGO` y `DELTA` suman 2048, y el CRC-32 de las 32 × 256 frecuencias escritas en orden como u16 little endian es `0xB14F03D9`.

```
0: 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16|16 16 16 16 16 16 16 16 16 16 16 16 16 16 16 16
1: = 0
2: = 0
3: = 0
4: = 0
5: = 0
6: = 0
7: = 0
8: = 0
9: 512 384 256 128|384 895 256|640 384 256|||||||||||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
10: 382 330 455 66 9|506 423 368 43 2|466 329 438 35 4|65 71 53 17|7 4 22|||||||||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
11: 347 325 345 62 46 1|347 325 316 108 41 7 1|344 311 447 108 58 1|53 122 92 43 16 2|41 45 91 19 23|1 4 1|0 2|||||||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
12: 412 342 238 141 73 33 13 5 2 1 1 1 1|343 289 205 123 64 29 12 4 2 1 1 1 1|239 205 149 92 49 23 10 4 1 1 1 1 1|142 123 92 59 33 16 7 3 1 1 1 1|73 64 49 33 19 10 4 2 1 1 1 1|33 29 23 16 10 5 3 1 1 1 1 1|13 12 10 7 4 3 1 1 1 1 1 1|5 4 4 3 2 1 1 1 1 1 1|2 2 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1|1 1 1 1 1 1 1|1 1 1|||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
13: 296 260 200 137 84 47 24 11 5 2 1 1 1 1 1|260 229 178 123 76 43 22 10 5 2 1 1 1 1 1|200 178 141 100 62 35 18 9 4 2 1 1 1 1 1|137 123 99 72 46 27 14 7 3 1 1 1 1 1 1|84 76 63 46 31 18 10 5 2 1 1 1 1 1|47 43 35 27 18 11 7 3 2 1 1 1 1 1|24 22 18 14 10 6 4 2 1 1 1 1 1 1|11 10 9 7 5 3 2 1 1 1 1 1 1|5 5 4 3 2 2 1 1 1 1 1 1 1|2 2 2 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1|1 1 1 1|0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
14: 211 192 160 121 85 56 34 19 11 5 3 1 1 1 1 1|192 176 147 112 79 52 32 18 10 5 3 1 1 1 1 1|159 147 124 96 69 45 28 16 9 5 2 1 1 1 1 1|121 112 96 76 55 36 23 13 7 4 2 1 1 1 1 1|85 79 69 55 40 27 18 10 6 3 2 1 1 1 1 1|56 52 45 36 27 19 12 8 4 2 1 1 1 1 1 1|34 32 28 23 17 12 8 5 3 2 1 1 1 1 1 1|19 18 16 13 10 7 5 3 2 1 1 1 1 1 1 1|11 10 9 7 6 4 3 2 1 1 1 1 1 1 1|5 5 5 4 3 2 2 1 1 1 1 1 1 1 1|3 3 2 2 2 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 0 0 0 0 0 0 0 2
15: 572 442 269 131 53 18 6 2 1 1 1|442 350 218 108 45 16 5 1 1 1 1|268 217 141 73 31 11 4 1 1 1 1|131 108 73 41 18 7 2 1 1 1 1|53 44 31 18 9 4 1 1 1 1|18 16 11 7 4 2 1 1 1 1|6 5 4 2 1 1 1 1 1 1|2 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1|1 1 1 1 1 1 1|1 1 1 1 1|||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
16: = 0
17: = 0
18: 3984 28 20 0 0 0 0 1 0 1|25 5 1 1|23 1 3|0 1|1|||||||||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
19: 3680 96 76 2 1|107 25 4 1 1|73 4 18 1 1|1 1|2 0 1|||||||||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
20: 3352 158 147 2 2|166 51 9 0 1|139 10 41 1 1|2 4 1 0 1|3 1 3|||||||||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
21: 2982 223 218 4 4 1 0 0 1 0 0 0 1|213 78 28 1 3|195 28 79 2 2 0 0 1 1|4 4 2 1 1|6 1 4 1 1|1 1|1 1||1|||||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
22: 2240 385 366 4 4 1|389 92 59 2 2 0 1|376 66 82 3 1|4 3 1 1 1|3 1 2 1 1|0 0 0 0 1|1 0 1||0 1|||||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
23: 1898 432 432 5 5 1 1|434 114 90 2 2 0 1|433 89 119 2 2 1 1|4 3 1 1 1 1|5 1 3 1 1|1 0 1 0 0 1|1 1 1||1 1||1|||||0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
24: 1412 471 466 16 16 1 1|469 185 153 8 6 1 1|466 152 184 5 7 1 1|16 8 5 1 1 0 1|15 5 8 1 1|1 1 1 0 1|1 1 1 1||1|||||0 0 0 0 1|0 1|0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
25: 1021 444 443 48 47 1 1 1|445 233 196 28 23 1 1 0 1|446 196 226 22 26 1 1 1 1|47 29 22 4 3 1 1 1 0 0 1|47 22 28 3 4 1 1|1 1 1 1 1 1 1 0 1|1 1 1 1 1 1 1|1 0 1 0 1|1 1 1 1 0 1 0 0 0 1||0 0 1||||0 1|0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
26: 744 408 407 74 74 5 5 1 1 1|405 249 218 51 38 3 3 1 1 1 1|409 218 250 39 48 3 3 1 1 1|72 51 41 12 8 1 1 1 1|72 42 49 8 12 1 1 1 1 0 0 1|5 3 3 1 1 1 1 0 1|4 3 3 1 1 1 1 1 1|1 1 1 1 1 1 1 1|1 1 1 1 1 1 0 1 0 1|0 0 1 0 1|1 1||0 1 0 0 0 1||1|0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1
27: 542 344 345 99 97 13 12 1 1 1 1|344 240 220 72 61 10 9 1 1 1 1 0 1|345 220 241 63 72 9 10 1 1 1 1|99 71 62 25 19 4 3 1 1 1 1 0 1|98 63 71 20 25 3 4 1 1 1 1 1|13 10 9 4 3 1 1 1 1 0 1|13 9 10 3 4 1 1 1 1 1 0 1|1 1 1 1 1 1 1 1 1 0 1|1 1 1 1 1 1 1 1 1 1 1 0 1|1 1 1 0 1 0 1|1 1 1 1 1 1 1 1|1 0 1 0 0 0 1|1 1 0 1 0 1 0 0 0 1|1 0 1|1 1|0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 2
28: 656 377 217 106 59 26 15 7 4 2 2 1 1 1 1 1|381 277 169 87 48 22 12 6 4 2 1 1 1 1 1 1|217 169 120 64 40 18 11 5 3 2 1 1 1 1 1 1|106 87 64 40 25 13 8 4 3 2 1 1 1 1 1 1|58 48 40 24 18 9 6 3 2 1 1 1 1 1 1 1|26 22 18 13 9 6 4 3 2 1 1 1 1 1 1 1|15 12 11 8 6 4 3 2 1 1 1 1 1 1 1 1|7 6 5 4 3 3 2 1 1 1 1 1 1 1 1 1|4 4 3 3 2 2 1 1 1 1 1 1 1 1 1 1|2 2 2 2 2 1 1 1 1 1 1 1 1 1 1 1|2 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 15
29: 1377 560 185 58 20 8 4 2 1 1 1 1 1 1 1 1|561 316 122 42 15 7 3 1 1 1 1 1 1 1 1 1|185 122 60 25 11 5 2 1 1 1 1 1 1 1 1 1|58 42 25 13 7 3 2 1 1 1 1 1 1 1 1 1|20 15 11 7 4 2 1 1 1 1 1 1 1 1 1 1|8 7 5 3 2 1 1 1 1 1 1 1 1 1 1|4 3 2 2 1 1 1 1 1 1 1 1 1 1|2 2 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1|1 1 1 1 1 0 0 0 0 0 0 0 0 0 0 2
30: 1087 512 206 78 30 13 6 3 2 1 1 1 1 1 1 1|513 322 148 59 24 10 5 3 1 1 1 1 1 1 1 1|207 148 81 37 17 8 4 2 1 1 1 1 1 1 1 1|78 60 37 21 11 5 3 2 1 1 1 1 1 1 1 1|29 24 17 11 6 4 2 1 1 1 1 1 1 1 1 1|13 10 8 6 4 2 2 1 1 1 1 1 1 1 1 1|6 5 4 3 2 2 1 1 1 1 1 1 1 1 1 1|3 3 2 2 1 1 1 1 1 1 1 1 1 1 1 1|2 2 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 0 0 1|1 1 1 1 1 1 1 1 1 1 0 0 0 0 0 4
31: 862 452 214 95 42 19 9 5 3 2 1 1 1 1 1 1|456 309 161 75 34 16 8 4 2 2 1 1 1 1 1 1|215 162 98 51 25 12 6 4 2 1 1 1 1 1 1 1|95 75 51 30 17 9 5 3 2 1 1 1 1 1 1 1|41 34 24 16 10 6 4 2 1 1 1 1 1 1 1 1|19 16 12 9 6 4 3 2 1 1 1 1 1 1 1 1|9 8 6 5 4 2 2 1 1 1 1 1 1 1 1 1|5 4 4 3 2 2 1 1 1 1 1 1 1 1 1 1|3 3 2 2 1 1 1 1 1 1 1 1 1 1 1 1|2 2 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 1 1|1 1 1 1 1 1 1 1 1 1 1 1 1 0 1 8
LARGO: 1 435 392 386 338 227 269
DELTA: 248 133 83 59 43 35 26 19 14 10 7 5 4 3 3 2 2 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 2 3 4 5 8 11 16 22 27 28 33 35 39 40 32 27 24 24 25 22 18 14 11 8 6 5 4 3 2 2 2 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 2 3 4 6 8 12 19 29 43 63 103 160 203
ESTRECHAR: 0 0 0 0 0 0 0 0 0 0 0 0 1 1 1 0 0 0 0 0 0 0 0 0 0 0 0 0 1 0 0 0
```

## Anexo B. Ramas que no se emiten

El lector en C++ acepta otras variantes, de perfiles de investigación. Los perfiles compactos no las escriben; se determinó leyendo el código y ninguna apareció en las pruebas. El lector de referencia las rechaza con un mensaje que cita este anexo. Este documento no las especifica.

| Dónde | Variante |
|---|---|
| Indicador 16 | Repeticiones con un largo de tabla en todos los grupos, y la combinación 16 + 32, que es inválida |
| Indicador 64 | Tratamiento de picos recortados |
| Primer byte de la carga `0xFE` | Prefijo de piso |
| Primer byte de la carga `0xFD` | Grupo espectral |
| Control, `nw = 1` | Grupos de precisión |
| Control, bit 4 en 0 | Octavas en árbol completo en vez de cascada |
| Control, bases 2 y 3 | Otras transformaciones estéreo |
| Control, bit 7 | Duración variable de la adaptación |
| Control, bit 8 en 0 | Bloques sin árbol |
| Control, bits 10 a 15 | Otras opciones de predicción y codificación |
| Control, otras profundidades | Octavas de 1 a 5 y de 7 a 9 niveles |
| Extensión, otros filtros | 128 y los demás múltiplos de 8, hasta 112 con 16 bits y hasta 80 con 24 |
| Extensión, modo 1 | Regresión en todos los bloques, sin cruce |
| Extensión, bits 16 a 31 | `0x5632` (parámetros de bloque compactos) y otras codificaciones de residuos |
| Primera palabra del flujo | `0x54414C00` y otros flujos |
| Filtro, orden ≥ 128 | Diferencias fijas de orden 0 a 4 |
| Cruce estéreo, modo 4 | 25 coeficientes |
| Tabla de repeticiones, bit 6 en 0 | Reconstrucción con redondeo simple |

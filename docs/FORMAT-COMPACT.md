# The compact .petal format (PETAL v4)

> Junco writes two formats with the `.petal` extension. This is the **compact** one, used by the `compacto` and `compacto-fuerte` profiles. The one used by the other profiles, including the default, is in [FORMAT-UNITS.md](FORMAT-UNITS.md). They are told apart by the first four bytes.

This document is enough to write a decoder for the `.petal` files produced by Junco's `compacto` and `compacto-fuerte` profiles without looking at the C++ code. It is normative: where it says "invalid", the decoder must reject the file.

The reader [herramientas/lector_referencia.py](../herramientas/lector_referencia.py) follows these same sections in pure Python. [§16](#16-what-has-been-verified) says which parts were checked against the C++ reader and which are described only from reading the code. [Annex B](#annex-b-branches-never-emitted) lists what the C++ reader also accepts but no profile writes.

## 1. Conventions

- Every integer of more than one byte is **little endian**. `u8`, `u16`, `u24` and `u32` are unsigned; `i8`, `i16` and `i32` are two's complement. `f32` is IEEE 754 binary32.
- `a >> b` on a signed integer is arithmetic: it rounds towards minus infinity.
- `a / b` between integers **truncates towards zero**, as in C. Where division rounding down is needed, it is stated.
- `s32(x)` is the low 32 bits of `x`, read as a signed integer. `s16`, `s18` and `s24` do the same with 16, 18 and 24 bits. Overflow is never an error unless stated: the remainder is taken.
- Intermediate values are computed without overflow. 64 signed bits are enough.
- `zigzag⁻¹(z) = (z >> 1) ^ −(z & 1)`: 0, 1, 2, 3… represent 0, −1, 1, −2…
- `bits(x)` is the number of bits of a non-negative integer: `bits(0) = 0`, `bits(255) = 8`.
- `clamp(x, a, b)` is `min(max(x, a), b)`.
- **CRC-32** is zlib's (reflected polynomial `0xEDB88320`, initial value and final mask `0xFFFFFFFF`).
- A **zlib stream** is that of RFC 1950, with header and Adler-32. It must end exactly where the field that contains it ends.
- A **pair** is a left and a right sample from the same instant. `n` is the number of pairs, of the track or of the group depending on context.

## 2. General structure

```
header              28 bytes
header CRC           4 bytes
metadata             0 to 16 MiB    (§11)
group 0 … group k                   (§4), of 262,144 pairs; the last may be shorter
tags                 optional       (§13)
```

There is no index or padding. The number of groups is `⌈n / 262144⌉`.

To rebuild each group, in this order:

1. Decode the residuals (§5).
2. Undo the adaptive prediction (§6).
3. Undo the stereo cross filter and the linear prediction, block by block (§7).
4. Join the octaves (§8).
5. Restore the common bits and go from mid and difference to left and right (§9).
6. Add the repetitions (§10).
7. Restore the original amplitudes (§11).
8. Pack the PCM and accumulate its CRC (§12).

Steps 1 to 5 depend only on the group. Step 6 uses the output of step 6 itself at any earlier point in the track. Step 7 is sequential only with the grid (§11.3).

## 3. Header

| Byte | Type | Field |
|---:|---|---|
| 0 | u32 | Mark `0x41544550`: the bytes `PETA` |
| 4 | u32 | Version `0x0000044C`: the bytes `4C 04 00 00` |
| 8 | u32 | Samples per second, from 8000 to 384,000 |
| 12 | u32 | `n`, pairs in the track, from 1 to 715,827,876 |
| 16 | u32 | CRC-32 of all the output PCM (§12) |
| 20 | u32 | Flags |
| 24 | u32 | Metadata length, up to 16,777,216 |
| 28 | u32 | CRC-32 of bytes 0 to 27 followed by the metadata |
| 32 | | Metadata |

There are always two channels.

**Flags:**

| Value | Meaning |
|---:|---|
| 1, 2, 8 | Type of amplitude metadata, see the next table |
| 4 | The PCM is 16-bit. If absent, it is 24-bit |
| 32 | At least one group carries repetitions, and the envelope changes (§4.1) |
| 16, 64 | Variants that are not emitted (Annex B) |

Not counting bit 32, the only valid values are:

| Value | PCM | Metadata |
|---:|---|---|
| 0 | 24 | None |
| 4 | 16 | None |
| 1 | 24 | Quarter map (§11.2) |
| 2 | 24 | Grid (§11.3) |
| 6 | 16 | Grid (§11.3) |
| 3 | 24 | Alphabet (§11.4) |
| 8 | 24 | Affine (§11.5) |
| 12 | 16 | Density (§11.6) |

The metadata length is zero if and only if the type is "none".

From here on, `step` is 4 with 16-bit PCM and 6 with 24-bit PCM: the bytes in a pair.

## 4. Groups

### 4.1 Envelope

Without flag 32:

```
u32 length | u32 CRC-32 of the payload | payload
```

With flag 32, each group starts with a u32 `w`. If bit 31 of `w` is one, a repetition table (§10) comes first and then the group:

```
u32 w = 0x80000000 + table length | u32 CRC-32 of the table | table
u32 length | u32 CRC-32 of the payload | payload
```

If bit 31 is zero, `w` is already the payload `length` and that group has no repetitions.

The table length goes from 1 to 53,249 bytes. The payload length, from 8 to `6·n + 4`, where `n` is the group's pairs.

### 4.2 Literal group

If the first u32 of the payload is **0**, the uncompressed pairs follow, in the format of §12. The payload length must be exactly `step·n + 4`. These pairs are the output of step 5: the repetitions, if any, and the amplitude restoration are still applied to them.

### 4.3 Compressed group

The payload length is a multiple of 4. The payload is read as u32 words: `w[0]`, `w[1]`…

```
w[0]          control
w[1]          extension
w[2]          common scale, only if bit 512 of control is set
…             block parameters (§7), up to w[nw − 1]
w[nw] …       residual stream (§5), to the end of the payload
```

**Control:**

| Bits | Field | Values emitted |
|---|---|---|
| 0 to 3 | Octave depth (§8) | 6 if `n ≥ 8192`; 0 if not |
| 4 | Cascaded octaves | 1 |
| 5 and 6 | Stereo basis (§7.7 and §9) | 1; 0 in some 24-bit groups |
| 7 | Duration | 0 |
| 8 | Blocks with a tree (§7.2) | 1 |
| 9 | There is a common scale (§9) | 0 or 1 |
| 10 to 15 | | 0 |
| 16 to 31 | `nw`, parameter words including control | more than 2 and fewer than the payload's words |

**Extension:**

| Bits | Field | Values emitted |
|---|---|---|
| 0 to 7 | Octave filter (§8) | 104 with 16-bit PCM; 16 with 24-bit PCM |
| 8 to 15 | Adaptive prediction mode (§6) | 0 and 2 to 10 |
| 16 to 31 | Residual coding | 8 (TA2 stream) |

The extension carries the filter even if the depth is 0. The other values are invalid or are in Annex B. A decoder limited to this document must reject them.

**Common scale:** `a = w[2] & 31`, `b = (w[2] >> 5) & 31`. Bits 10 to 31 are zero, `a` and `b` do not exceed 23, and the basis must be 1.

### 4.4 Residual layout

The group is cut into **blocks** of 4096 pairs; the last may be shorter. The stream delivers `2n` integers `i32`. The block that starts at pair `i` and has `m` pairs takes positions `2i` to `2i + 2m − 1`: first the `m` residuals of channel 0 and then the `m` of channel 1.

## 5. Residuals: the TA2 stream

It is a rANS coder with four states. A single stream covers the whole group. Let `M = 2n` and `tail = M mod 16`.

```
word 0           0x54413200 + initial scale (bits 0 to 7)
words 1 to 8     four u64 states, low half first
words …          renormalization stream, low bits, escapes and literals
at the end       `tail` i32 words: the last residuals, uncompressed
```

The stream has at least `9 + tail` words. Each initial state is in `[2³¹, 2⁶³)`. If `M < 16` the initial scale must be 0. Words are consumed forwards with a single cursor `p`, which starts at 9 and cannot go past the beginning of the tail.

### 5.1 Drawing a symbol

A table gives each symbol a frequency; the frequencies add up to `2^P`. Symbols are placed one after another, in increasing order: `start(s)` is the sum of the previous frequencies.

```
draw(state x, table, P):
    slot = x & (2^P − 1)
    s    = the symbol with start(s) ≤ slot < start(s) + freq(s)
    x    = (x >> P)·freq(s) + slot − start(s)
    if x < 2³¹:  x = x·2³² + word[p];  p += 1
```

The LARGO and DELTA tables (Annex A) have `P = 11` and always use state 0.

### 5.2 Runs

```
scale = the initial one
while residuals remain (of the first M − tail):
    m = 16 << draw(state 0, LARGO)            16, 32, … 1024; no more than those remaining
    read m residuals with `scale`
    if residuals still remain:
        scale = (scale + draw(state 0, DELTA)) mod 256
```

A run may cross block and channel boundaries.

At the end, the four states must be exactly `2³¹` and `p` must have reached the beginning of the tail.

### 5.3 Scale

- **126**: the `m` residuals are 0. Nothing is read.
- **127**: `m` `i32` words with the residuals follow.
- Any other value: let `s = scale & 127`. If `s > 100`, it is invalid. If not:

```
row = 16·(scale >> 7) + (s if s < 12; otherwise 12 + (s & 3))
k   = (0 if s < 8; otherwise (s − 8) >> 2) − ESTRECHAR[row]
r   = k if k < 10; otherwise 0
```

`row` chooses one of the 32 couple tables in Annex A, with `P = 12`. `k` is the number of low bits of each residual that are not modeled. With the tables in Annex A, `k` goes from 0 to 22.

The run is read in portions of `t = min(128, m)` residuals. Because `m` is a power of two, a whole number of portions always fits. Each portion has: if `k ≥ 10`, the low bits (§5.5); and then `t/2` couples (§5.4).

### 5.4 Couples

Couple number `i` of the portion (from 0) uses state `x = state[i mod 4]` and gives two consecutive residuals:

```
low = x & (2^(2r) − 1)
x   = x >> 2r
q   = draw(x, COUPLES[row], 12)              renormalizes x as in §5.1
if q = 255:  e = word[p];  p += 1;  u = e & 65535;  v = e >> 16
otherwise:   u = q & 15;  v = q >> 4
z₀ = (u << r) | (low & (2^r − 1))
z₁ = (v << r) | (low >> r)
```

The renormalization word is read before the escape word.

If `k ≥ 10`, then `z = s32((z << k) | low bits of that position)`, treated as u32. The residual is `zigzag⁻¹(z)`.

### 5.5 Separate low bits

Only with `k ≥ 10`. They take `⌈t·k / 32⌉` words, before the portion's couples.

- **`t = 128`**: there are `4k` words in four interleaved columns. Column `c` (0 to 3) is made of words `p + 4j + c`, with `j` from 0 to `k − 1`, and contains the values of positions `4i + c`, with `i` from 0 to 31. Within a column the `k`-bit values go one after another, from the least significant bit of the first word.
- **`t < 128`**: the `t` values go one after another, also from the least significant bit. The bits left over in the last word must be zero.

## 6. Adaptive prediction

It corrects the residuals with weights that the decoder computes from what has already been rebuilt; they are not stored. It works on each block separately, on `a` (residuals of channel 0) and `b` (channel 1), and modifies them in place. All state starts at zero in each block.

### 6.1 Operations

```
lim(x)         = clamp(x, −2²², 2²²)
correct(x, p)  = s32(x + ((p + 2048) >> 12))
```

### 6.2 Adaptive cross filter ⟨W, F, G⟩

```
xx = yy = xy = 0;  q = 0;  reverse = false
for each section of W samples of the block (the last may be shorter):
    if q ≠ 0, for each position j of the section:
        if reverse:  a[j] = correct(a[j], q·b[j])
        otherwise:   b[j] = correct(b[j], q·a[j])
    with the section's values already corrected:
        xx += Σ lim(a)²        − (xx >> F)
        yy += Σ lim(b)²        − (yy >> F)
        xy += Σ lim(a)·lim(b)  − (xy >> F)
    reverse = xx < yy
    d = max(0, bits(xx | yy) − 24)
    A = max(xx, yy) >> d;  B = min(xx, yy) >> d;  C = xy >> d
    q = 0
    if B ≠ 0 and C·C·G > A·B:
        q = C·4096 / A − B·4096 / (G·C)
```

In the three sums, the shifted value is the one before the update. The two divisions truncate towards zero separately.

### 6.3 Regression

It is applied to one channel `x` of a block, in sections of 32. Samples before the block are 0.

```
xx = x1 = x2 = 0;  q1 = q2 = 0
for each section:
    for each j of the section, in order:
        if q1 ≠ 0 or q2 ≠ 0:  x[j] = correct(x[j], q1·x[j−1] + q2·x[j−2])
    xx += Σ lim(x[j])²             − (xx >> 2)
    x1 += Σ lim(x[j])·lim(x[j−1])  − (x1 >> 2)
    x2 += Σ lim(x[j])·lim(x[j−2])  − (x2 >> 2)
    d = max(0, bits(xx) − 22)
    A = xx >> d;  B = clamp(x1 >> d, −A, A);  C = clamp(x2 >> d, −A, A)
    q1 = q2 = 0
    if A ≠ 0:
        den = A·A − B·B;  num = C·A − B·B
        if den > A·A / 32:
            c = clamp(num·4096 / den, −4095, 4095)
            if c·c·128 > 4096²:  q2 = c − 4096² / (128·c)
        if B·B·128 > A·A:
            q1 = B·(4096 − q2) / A − A·4096 / (128·B)
```

`x[j−1]` and `x[j−2]` are already corrected values and cross section boundaries.

### 6.4 Selective regression

It is applied to a range of blocks, grouped in threes from the beginning of the range; the last group may have one or two. For each channel of each block, a hint is computed from its first 32 samples, which the regression never modifies:

```
hint(x):
    a = Σ lim(x[i])²;  b = Σ lim(x[i])·lim(x[i−1]);  c = Σ lim(x[i])·lim(x[i−2])     i from 2 to 31
    if a < 120:  0
    d = max(0, bits(a) − 22)
    a = a >> d;  b = clamp(b >> d, −a, a);  c = clamp(c >> d, −a, a)
    min(1024, (b·b + c·c)·1024 / (a·a))
```

Blocks of fewer than 32 pairs are not counted. Let `k` be the number of hints in the trio, two per block counted. If `k > 0` and the sum of the hints is at least `110·k`, the regression is applied to both channels of the trio's blocks; if not, to none. A block of fewer than 32 pairs is treated like its trio, to no effect: the first section is never corrected.

### 6.5 Modes

Let `h = 0` if `n < 8192` and `h = min(n, (⌈n/2⌉ + 2047) & ~4095)` if not, where `& ~4095` rounds down to a multiple of 4096. `[h, n)` contains the highest octave.

| Mode | First, in all blocks | Then |
|---:|---|---|
| 0 | | |
| 2 | Cross ⟨32, 2, 128⟩ | Regression in `[h, n)` |
| 3 | | Selective regression in `[0, n)` |
| 4 | Cross ⟨32, 2, 128⟩ | Selective regression in `[h, n)` |
| 5 | Cross ⟨32, 2, 128⟩ | |
| 6 | Cross ⟨32, 2, 128⟩ | Regression in `[0, n)` |
| 7 | Cross ⟨16, 1, 16⟩ | |
| 8 | Cross ⟨16, 1, 16⟩ | Selective regression in `[h, n)` |
| 9 | Cross ⟨16, 1, 16⟩ | Selective regression in `[0, n)` |
| 10 | Cross ⟨16, 1, 8⟩ | |

## 7. Linear prediction blocks

### 7.1 Parameters

Block parameters are stored in order, as a bit sequence: from the least significant to the most significant of each word. Each block starts on a new word. Each block has:

```
tree of channel 0 | tree of channel 1 | stereo cross filter | padding to complete the word
```

After the last block the cursor must be exactly at `w[nw]`. The padding is written as zeros, but the C++ reader does not check it.

### 7.2 Tree

The tree divides the channel's `m` samples into sections, each with its own filter.

```
node(m):
    if m > 512:
        if read(1) = 1:  node(m div 2);  node(m − m div 2);  done
    read a filter (§7.3) that applies to all m samples
```

With 512 samples or fewer there is no split bit.

### 7.3 Filter

```
order = read(8)                        up to 96; the profiles write up to 48
for j from 0 to order − 1:
    if j < 3:   q[j] = i8 of read(8)   −128 is invalid
    otherwise:  c = number of 0 bits before the first 1, up to 7; consume the 1 as well
                q[j] = zigzag⁻¹(2^c + read(c) − 1)
```

### 7.4 From indices to coefficients

```
reflection(q):
    h = |q|
    b = (32 − h mod 16) << (16 − h div 16)          if h < 80
        (16 − h mod 8)  << (12 − (h − 80) div 8)    if h ≥ 80
    v = 2²¹ − b, with the sign of q                 reflection(0) = 0

for k from 0 to order − 1:
    c = reflection(q[k])
    new[i] = a[i] − ((c·a[k−1−i] + 2²⁰) >> 21)      for i from 0 to k − 1, with the previous a
    a = new;  a[k] = c
```

Every `a[i]` must fit in i32; if not, the file is invalid.

### 7.5 Stereo cross filter

```
mode = read(3)                         0 to 3
if mode ≠ 0:
    s = read(5);  P = 1, 5 or 13 depending on the mode;  P times: f[j] = i8 of read(8)
```

It is undone before synthesis, with the residuals `e₀` and `e₁` of the whole block, of `m` samples. With `c = P div 2`, for `i` from `c` to `m − c − 1`:

```
e₁[i] = s32(e₁[i] + ((Σ f[j]·e₀[i + j − c] + ((1 << s) >> 1)) >> s))        j from 0 to P − 1
```

Samples at the edges are not touched. If `m < P`, none is.

### 7.6 Synthesis

For each channel, sample by sample, with the filter of the section it belongs to:

```
x[t] = s32(e[t] + ((Σ a[j]·x[t − 1 − j] + 2²⁰) >> 21))                      j from 0 to order − 1
```

History carries over from one section to the next and from one block to the next. At the start of the group it is 0. With order 0, `x[t] = e[t]`.

### 7.7 Basis 0

If the basis is 0, each block's channels are mid and difference and are converted **before** the octaves, with the formula in §9. Synthesis of the following blocks keeps using the unconverted history. With basis 1 the conversion is done after the octaves.

## 8. Octaves

Only if the depth is not 0. Before starting, every value must fit in 24 signed bits; if not, the file is invalid.

Each of the group's channels has the lowest band at the beginning:

```
join(x, n, depth):
    if depth = 0 or n < 2:  return x
    A = n − n div 2;  B = n div 2
    low = join(x[0 … A−1], A, depth − 1);  high = x[A … n−1]
    low[i]  −= filter of high, with p = i − 1          all the lows first
    high[i] += filter of the corrected low, with p = i
    return low[0], high[0], low[1], high[1], …
```

The filter has eight symmetric coefficients and repeats the end value when it goes outside the band:

```
S(source, p) = Σ C[j]·(source[p − j] + source[p + j + 1])       j from 0 to 7
               with each index clamped to [0, length − 1]
```

For `p = −1`, the indices are `−1 − j` and `j`.

| | Filter 104 (16-bit PCM) | Filter 16 (24-bit PCM) |
|---|---|---|
| `C` | 5164, −1590, 812, −451, 245, −122, 48, −10 | 42014865, −12243580, 5574777, −2580604, 1076434, −366998, 86199, −6661 |
| `f` | 13 | 26 |
| Result | `s18` | `s24` |

```
low[i]  = sNN(low[i]  − ((S(high, i − 1) + 2^f) >> (f + 1)))
high[i] = sNN(high[i] + ((S(low, i) + 2^(f−1)) >> f))
```

Taking the remainder to 18 or 24 bits is part of the format. `S` for filter 16 does not fit in 32 bits.

## 9. Common scale, mid and difference

With basis 1, on the whole group and after the octaves. The channels are now called `m` (mid, channel 0) and `d` (difference, channel 1).

```
if there is a common scale:  m = s32(m << a);  d = s32(d << b)
R = s32(m − (d >> 1))
L = s32(R + d)
```

## 10. Repetitions

A group can be predicted from earlier passages of the track. In this section positions `t` are absolute, in pairs from the beginning of the track, and `L` and `R` are the signals **after** adding the repetitions and **before** restoring the amplitudes (§11). References reach any earlier point, even within the same group.

### 10.1 Table

The first byte is control and the rest are the links.

| Bits | Field | Values emitted |
|---|---|---|
| 0 to 3 | Window `V`: 0 → 1024, 1 → 512, 2 → 256, 3 → 2048, 4 → 4096, 5 → 8192 pairs. More than 5 is invalid | 3 and 4 |
| 4 and 5 | Crossfade `F`: 0 → 0, 1 → 16, 2 → 64, 3 → 256 pairs | 2 |
| 6 | Exact reconstruction | 1 |
| 7 | 1: the links are uncompressed. 0: they are a zlib stream of 1 to 53,248 uncompressed bytes | 0 and 1 |

### 10.2 Links

The group is divided into windows of `V` pairs; the last may be shorter. Each window has two links: first the mid's and then the difference's.

```
u8  c               k = c & 7, terms, 0 to 5;  bit 3: equal weights;  c ≥ 16 is invalid
k times:
    u24 lag         from 1 to the absolute position where the window starts
    i16 weight      from −8191 to 8191, with 12 fractional bits
```

With equal weights, which require `k ≥ 2`, only the first term carries a weight and the others copy it. The links must be consumed completely.

### 10.3 Prediction

For a link and a position `t`, with `y = L + R` if it is the mid's and `y = L − R` if it is the difference's:

```
X = Σ weight·y[t − lag];   p = |Σ weight|
if p ≠ 2048 and |p − 2048| ≤ 4:   X = X·2048 / p              truncates towards zero
```

A link without terms gives 0. Let `u` be the position within the window. If `u < F`, it is mixed with the links of the previous window of the same group, also evaluated at `t`. In the group's first window, the previous links have no terms.

```
if u < F:    X = X_current·(u + 1) + X_previous·(F − 1 − u);   h = 12 + log₂ F
otherwise:   X = X_current;                                    h = 12
```

### 10.4 Sum

With `C` and `D` as the `X` values of the mid and the difference, and `l`, `r` as the output of §9 or §4.2:

```
L[t] = sNN(l + ((C + D + 2^(h−1)) >> h))
R[t] = sNN(r + ((C − D + 2^(h−1)) >> h))                    NN = PCM bits, 16 or 24
```

It advances sample by sample, because a lag can be shorter than the window. A group without a repetition table enters `L` and `R` unchanged.

## 11. Amplitude metadata

Some tracks use only part of the possible levels, for example because their volume was raised after quantization. In that case the encoded audio is a more compact version and the metadata says how to get back. Restoration is the last transformation and does not affect the references in §10.

### 11.1 Common elements

- **Variable integer:** 7 bits per byte, least significant group first; bit 7 indicates that another byte follows.
- **Bitmap:** bit `i` is in byte `i div 8`, position `i mod 8` (0 is the least significant).

The maps in §11.2 and §11.4 have 4,194,304 bytes: 2²⁴ bits for the left channel and 2²⁴ for the right. Bit `i` of a channel says whether level `i − 2²³` appears. They are traversed in **cells** of 4096 levels; within cell `j`, the levels present are taken in increasing order and `o` is the position, from 0 to 4095.

### 11.2 Quarter map (flag 1)

```
⌈n / 4096⌉ mask bytes, each 0 or 1 | zlib stream of the bitmap
```

The track is divided into blocks of 4096 pairs from the beginning. If a block's mask is 0, it is not modified. If it is 1, each value `y` must be in `[−2²¹, 2²¹)` and is replaced using its channel's table. In each cell, with `total` levels present (more than 1024 is invalid):

```
prev = −1;  left = total
for each level present o:
    prev = min(max((o + 2) div 4, prev + 1), 1024 − left);  left −= 1
    table[1024·j + prev − 2²¹] = 4096·j + o − 2²³
```

A value without an entry becomes `4·y`.

### 11.3 Grid (flags 2 and 6)

The track is a smaller one multiplied by one or two gains, with some exceptions.

| Byte | Type | Field |
|---:|---|---|
| 0 | u32 | Mark `0x31304750`: `PG01` |
| 4 | u32 | `n`, equal to the header's and no greater than 500,000,000 |
| 8 | f32, f32, u8 | Left channel: gains `a` and `b`, and `floor`, 0 or 1 |
| 17 | f32, f32, u8 | Right channel |
| 26 | u32 | CRC-32 of bytes 0 to 25 |
| 30 | | Zlib stream with the exceptions |

`a` and `b` are in `[1, 32]` and their product does not exceed 32.

For each block of 4096 pairs of the track, in order, with `m` pairs:

```
k = variable integer, of up to 3 bytes;  k ≤ 2m + 1
if k = 0:  the block does not change
otherwise:
    each value must fit in 24 signed bits
    each value of channel c goes through scale(x, a);  and if b ≠ 1, then through scale(x, b)
    pos = −1;  k − 1 times:
        w = variable integer, of up to 3 bytes
        pos += 1 + (w >> 2);   pos < 2m
        e = 1 if (w & 2) = 0;  otherwise, the next byte + 2
        if (w & 1):  e = −e
        add e to sample pos of the block, counting L₀, R₀, L₁, R₁, …
```

`scale(x, g)` is the product in binary32, rounded to even, taken to an integer: downwards if `floor = 1`, and to the nearest with ties to even if `floor = 0`. With integers:

```
mant = (bits of g & 0x7FFFFF) | 0x800000;   s = 150 − (bits of g >> 23)
P = |x|·mant, rounded to 24 significant bits, with ties to even
result = ±P / 2^s, rounded according to `floor`
```

The stream is consumed completely by the end of the track.

### 11.4 Alphabet (flag 3)

```
u32 mark 0x31304152 (RA01) | u32 left width | u32 right width | zlib stream of the bitmap
```

Each width goes from 0 to 3640. With width 0 the channel is not modified. If not, in each cell with `total` levels present (more than `width` is invalid):

```
prev = −1;  left = total
for each level present o:
    prev = min(max((o·width + 2048) div 4096, prev + 1), width − left);  left −= 1
    table[(j − 2048)·width + prev] = 4096·j + o − 2²³
```

Each value must be in `[−2048·width, 2048·width)`. One without an entry becomes 0.

### 11.5 Affine (flag 8)

The track is a sequence of integer indices that went through three gains, truncating each time. The metadata is a u32 with the uncompressed length, greater than 36 and no greater than `n div 4 + 4`, and a zlib stream with:

```
u32 mark 0x31304150 (PA01) | u32 n, no greater than 500,000,000
f32 g | f32 h | f32 k | f32 left phase | f32 right phase
u32 period, from 1 to 256 | `period` mask bytes, 0 or 1, with at least one 1
left channel | right channel
u32 CRC-32 of everything before it
```

Each channel:

```
u32 limit, from 1 to 8,388,608
u32 length in bytes | additional levels
u32 length in bytes | exceptions
```

Conditions: `1 ≤ g ≤ 32`, `0.5 ≤ h ≤ 1`, `1 ≤ k ≤ 8`, `1.1 ≤ g·h·k ≤ 32` and the phases in `[−1, 1]`.

**Levels.** The channel's list is the integers `u` from `−limit` to `limit`, in increasing order, that satisfy `mask[u mod period] = 1` (non-negative remainder) or appear as additional ones. The additional ones are variable integers of up to 5 bytes: each is how many positions are skipped from the previous one, and the first is counted from `−limit`. An additional level that is already in the mask is invalid.

**Value of a level.** Each operation is rounded to binary32, to even on ties:

```
v = truncate((u + phase)·g);   v = truncate(v·h);   value = truncate(v·k)
```

The sum and the product are rounded separately: a fused multiply-add will not do.

**Restoration.** Let `zero` be the number of negative levels in the list. The encoded value `x` is replaced by the value of level number `x + zero`; outside the list it is invalid.

**Exceptions.** They are couples of variable integers of up to 5 bytes: how many positions are skipped from the previous exception, counted in pairs of the track, and `e`, from 1 to 2048. `e div 2` is added if `e` is even and `−((e + 1) div 2)` if it is odd.

### 11.6 Density (flag 12)

```
u32 mark 0x31364150 (PA61) | u32 left slope | u32 right slope | zlib stream of 16,384 bytes
```

The stream is a map of 65,536 bits per channel; bit `i` says whether level `i − 32768` appears. Slopes go from 1 to 65,536. In each channel the non-negative levels, with `j = level`, and the negative ones, with `j = −1 − level`, are processed separately, always with `j` increasing:

```
prev = −1
for each j present:
    prev = max(prev + 1, (j·slope + 32768) >> 16);   prev > j is invalid
    non-negative:  table[prev] = j
    negative:      table[−1 − prev] = −1 − j
```

A value without an entry is invalid.

## 12. PCM and WAV

The output is `n` interleaved pairs, left and right, as signed integers of 2 or 3 bytes, little endian. The low 16 or 24 bits of each value are kept. The CRC-32 of all those bytes must match the one in the header.

`junco leer` adds a 44-byte WAV header at the front: `RIFF`, u32 `36 + step·n`, `WAVE`, `fmt `, u32 16, u16 1, u16 2, u32 samples per second, u32 `step` times samples per second, u16 `step`, u16 bits, `data`, u32 `step·n`. The other chunks of the source WAV are not kept.

## 13. Tags

If the file ends with the last group, there are no tags. If anything is left over, it must be exactly:

```
u32 mark 0x4741544A (JTAG) | u32 version = 1 | u32 length, up to 16,777,216
entries, `length` bytes
u32 CRC-32 of everything before it, from the mark
```

Each entry is `u16 key length | u32 value length | key | value`. The key cannot be empty and uses bytes from `0x20` to `0x7D`, without `=` or lowercase letters. Keys follow Vorbis usage: `TITLE`, `ARTIST`, `ALBUM`. Values are UTF-8 text, except `COVER`, which contains the cover image file. A decoder does not have to validate the contents of the values.

Any other data after the last group makes the file invalid.

## 14. Limits and rejections

| Limit | Value |
|---|---:|
| Samples per second | 8000 to 384,000 |
| Pairs | 1 to 715,827,876 |
| Amplitude metadata | 16 MiB |
| Tags | 16 MiB |
| Pairs per group | 262,144 |
| Pairs per block | 4096 |
| Repetition table | 53,249 bytes |
| Uncompressed links | 53,248 bytes |
| Uncompressed bitmaps | 4 MiB, or 16 KiB for the density one |

A decoder must reject, besides what each section calls invalid:

- an unknown mark, version or flags;
- any CRC that does not match, including the PCM's;
- a file that is cut short of what its lengths indicate, or with data left over;
- a zlib stream that is damaged, or longer or shorter than indicated;
- final rANS states other than `2³¹`, or unconsumed stream words;
- the Annex B values it does not implement.

Each length should be checked against what is left of the file before reserving memory. The grid's exception stream does not declare its size: it has to be decompressed in parts, or limited to 3 bytes per block plus 4 per sample.

The PCM's CRC is only known at the end. A player that delivers audio before then relies on each group's CRC.

## 15. Versions and compatibility

- The mark and version did not change between `petal` G19.1, Junco 1.2 and this repository.
- A file **without tags** can also be opened by those earlier readers.
- A file **with tags** cannot: they reject it because it has data after the last group. Removing the tags, with `junco etiquetar file.petal`, makes it compatible again.

This was checked with the `petal` executable included in Junco 1.2 and files from this repository: it read 263 of 263 without tags identically and rejected 42 of 42 with tags.

The format has no reserved fields that can be ignored. A decoder that finds an unknown value stops.

## 16. What has been verified

The reference reader and `junco leer` gave the same WAV, byte for byte, on **414 files**: 190 from excerpts of 4 to 18 seconds taken from 36 music files in nine genres, at 44.1, 48, 96 and 192 kHz, and 224 from synthetic signals of 1 pair to 25 seconds. Separately, three tracks of 73 to 131 seconds matched with both profiles. There are 16- and 24-bit files, from both profiles, with and without tags. To repeat it: `python3 pruebas/formato.py . TEMP_FOLDER [FLAC_FOLDER]`; without music it runs only the synthetic signals.

These were exercised, and matched:

| Section | Branches |
|---|---|
| §3 | The eight flag values without bit 32; bit 32 with types 0, 2 and 12 |
| §4 | Literal and compressed group, bases 0 and 1, depths 0 and 6, common scale |
| §5 | The seven run lengths; rows 7 to 15 and 18 to 31; every `k`, from 0 to 22; zeros, literals, escape, tail and both forms of low bits |
| §6 | Modes 0 and 2 to 10, the cross filter in both directions, trios chosen and not chosen |
| §7 | Orders 0 to 48, trees with and without splits, stereo cross filter 0 to 3 |
| §8 | Both filters, with even and odd pair counts |
| §10 | Windows of 2048 and 4096, crossfade of 64, links of 0 to 5 terms, equal weights, table with and without zlib |
| §11 | The five types: mask 0 and 1; grid with one and two gains, with and without floor, with direct blocks and short and long exceptions; alphabet on one and two channels; affine with period 1 and greater, additional levels and exceptions; density with slope equal to and less than 65,536 |
| §13 | With tags, including a `COVER` entry, and without them |

Some were seen in few files: mode 6, in three; the uncompressed repetition table, in one; row 7, in two; the quarter map, only in synthetic signals.

**Described from reading the code, with no test that exercises them:**

- §5.3: rows 0 to 6, 16 and 17. They use the same uniform table as 7 and 8, which were exercised.
- §7.3: orders 49 to 96. The profiles do not write them.
- §10: bit 32 combined with flags 1, 3 and 8.
- §10.1: windows of 256, 512, 1024 and 8192 and crossfades of 0, 16 and 256. The profiles do not write them.
- §11.2 and §11.4: values without an entry in the table. A correct encoder does not produce them.
- §3 and §11: tracks longer than 131 seconds. The size limits come from the code.

In addition, 660 deliberately damaged files were compared, many with their CRCs recomputed to reach the internal validations. The two readers agreed on accepting or rejecting all but one, which because of the damage had ended up using an Annex B branch.

To repeat the comparison with any 16- or 24-bit stereo WAV:

```sh
make
python3 herramientas/lector_referencia.py --verificar construido/junco track.wav another.wav
```

It prints the result for each profile, with and without tags, and how many times each branch was exercised. Excerpts are best: the reader takes 12 to 30 seconds on tracks of 73 to 131 seconds (Apple Silicon), and the verification reads each WAV four times.

## Annex A. Tables

This block is identical to the one in the reference reader, so its table names are in Spanish: `LARGO` is the run length and `ESTRECHAR` the narrowing of `k`. The originals are in `codec/nucleo/ruta/silbo/tallo_frecuencias.hpp`.

- Lines `0` to `31` are the couple tables (`P = 12`). `|` separates 16 groups: the group is `v` and the position within the group is `u`, so the symbol is `16·v + u`. Zeros at the end of each group are omitted. `= M` means the table is the same as the one on line `M`. Symbol 255 is the escape.
- `LARGO` has 7 frequencies and `DELTA` 256, both with `P = 11`.
- `ESTRECHAR` has one value per row.

To check the copy: each couple table adds up to 4096, `LARGO` and `DELTA` add up to 2048, and the CRC-32 of the 32 × 256 frequencies written in order as little endian u16 is `0xB14F03D9`.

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

## Annex B. Branches never emitted

The C++ reader accepts other variants, from research profiles. The compact profiles do not write them; this was determined by reading the code, and none appeared in the tests. The reference reader rejects them with a message that cites this annex. This document does not specify them.

| Where | Variant |
|---|---|
| Flag 16 | Repetitions with a table length in every group, and the combination 16 + 32, which is invalid |
| Flag 64 | Treatment of clipped peaks |
| First payload byte `0xFE` | Floor prefix |
| First payload byte `0xFD` | Spectral group |
| Control, `nw = 1` | Precision groups |
| Control, bit 4 at 0 | Octaves as a full tree instead of a cascade |
| Control, bases 2 and 3 | Other stereo transforms |
| Control, bit 7 | Variable duration of the adaptation |
| Control, bit 8 at 0 | Blocks without a tree |
| Control, bits 10 to 15 | Other prediction and coding options |
| Control, other depths | Octaves of 1 to 5 and 7 to 9 levels |
| Extension, other filters | 128 and the other multiples of 8, up to 112 with 16 bits and up to 80 with 24 |
| Extension, mode 1 | Regression in all blocks, without the cross filter |
| Extension, bits 16 to 31 | `0x5632` (compact block parameters) and other residual codings |
| First word of the stream | `0x54414C00` and other streams |
| Filter, order ≥ 128 | Fixed differences of order 0 to 4 |
| Stereo cross filter, mode 4 | 25 coefficients |
| Repetition table, bit 6 at 0 | Reconstruction with simple rounding |

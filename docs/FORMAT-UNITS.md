# The .petal unit format (UNI1, version 1)

This document is enough to write a decoder for the files produced by the `minimo`, `rapido`, `medio`, `normal` and `fuerte` profiles without looking at the C++ code. Where it says "invalid", the decoder must reject the file. The `compacto` and `compacto-fuerte` profiles use another format, described in [FORMAT-COMPACT.md](FORMAT-COMPACT.md). Both use the `.petal` extension and are told apart by the first four bytes.

[herramientas/lector_unidades.py](../herramientas/lector_unidades.py) follows these same sections in pure Python.

## 1. Conventions

Those of [FORMAT-COMPACT.md §1](FORMAT-COMPACT.md#1-conventions) apply: little endian, arithmetic `>>`, `zigzag⁻¹`, `s32(x)` and zlib's CRC-32. In addition:

- A **word** is a `u32`. A **pair** is a left and a right sample from the same instant.
- `Q = 21`. Predictors are computed with integers that have `Q` fractional bits.
- Data read "as bits" goes from the lowest bit to the highest, and within a field the first bit is the least significant.

## 2. File

```
header              20 bytes
unit 0 … unit k     (§3), of N pairs; the last one may be shorter
tags                optional, the same as FORMAT-COMPACT.md §13
```

| Byte | Type | Field |
|---:|---|---|
| 0 | u32 | Mark `0x31494E55` ("UNI1") |
| 4 | u32 | Sample rate, from 8,000 to 384,000 |
| 8 | u32 | Pairs in the track, from 1 to 715,827,876 |
| 12 | u16 | `N`, pairs per unit. Always 2048 |
| 14 | u8 | Bits: 16 or 24 |
| 15 | u8 | Version: 1 |
| 16 | u32 | CRC-32 of the previous 16 bytes |

There are `⌈pairs / N⌉` units. There is no index: each unit gives its length in its first four bytes, so walking through those headers is enough.

**Each unit is decoded on its own.** It uses no sample, table or state from any other.

## 3. Unit

| Word | Contents |
|---:|---|
| 0 | Bits 0 to 15: `0x754A`. Bits 16 to 31: unit length in words, including the header; minimum 3 |
| 1 | Bits 0 to 23: unit number, from 0. Bits 24 to 31: `mode` |
| 2 | CRC-32 of words 0 and 1 and of everything after word 2 |

| Bit of `mode` | Value | Meaning |
|---:|---:|---|
| 0 | 1 | Short unit: the next word says how many pairs it has, `n` |
| 1 | 2 | Literal |
| 2 | 4 | Empty |
| 3 | 8 | The cross-channel filter goes from the second channel to the first (§8.1) |
| 4 and 5 | 16 and 32 | Stereo basis, from 0 to 3 (§9) |
| 6 | 64 | The cross-channel sum is taken as `s32` (§8.1) |
| 7 | 128 | A single rANS state instead of four |

Without bit 0, `n = N`. In every case `n` must be `min(N, pairs − number·N)`.

- **Empty and not literal:** `n` pairs of zeros.
- **Empty and literal:** one PCM pair follows, 4 or 6 bytes, repeated `n` times.
- **Literal:** `n` PCM pairs follow, left and right interleaved, 16 or 24 bits, little endian.
- **All other cases:** states (§4), tree (§5), errors (§6) and loose data (§7), in that order. Work is done on `nn = ⌈n / 128⌉ · 128` pairs, and the surplus is discarded at the end.

## 4. States

The initial value of the states follows, a `u64` each: one if bit 7 of `mode` is set, four if not. Then come words that are consumed in order.

`draw(x, table, P)`, with frequencies that add up to `2^P`:

```
slot = x mod 2^P
s    = the symbol that slot belongs to; f, its frequency; c, the sum of the previous ones
x    = (x >> P)·f + slot − c
if x < 2^31:  x = x·2^32 + next word
```

## 5. Tree and predictors

First all of channel 0 and then channel 1, always with state 0. It starts with a leaf of length `nn` at level 0:

1. If the length is greater than 512 and the level is less than 3, a symbol is drawn with frequencies `{p, 4096 − p}` and `P = 12`, where `p` = 1600, 2048 and 2048 for levels 0, 1 and 2. If it is 0, the leaf splits into two halves of the next level: the left one is read in full first, and then the right one.
2. If it did not split, it is a leaf. Its **order** is drawn with the `ORDEN` table (`P = 12`, from 0 to 48), and cannot exceed the length.
3. An index is drawn for each `k` from 0 to order − 1, with the `Qk` table (`P = 12`, 85 symbols). The index is the symbol minus 42.

## 6. Errors

They are `2·nn` consecutive integers: the `nn` of channel 0 and the `nn` of channel 1. They are read in runs, and a run may start in one channel and end in the other.

**Scale** `e`, from 0 to 255, with state 0. The first in the unit takes 8 uniform bits: `e = (x >> 4) mod 256`, `x = (x >> 12)·16 + x mod 16`, and it is renormalized as in §4. The others add a `DELTA` symbol (`P = 11`) to the previous one, modulo 256.

**Length** of the run: `16 << s`, with `s` from the `LARGO` table (`P = 11`). It cannot go past what is left.

If `e = 126`, the whole run is zero. If not, with `t = e mod 128`, which cannot be greater than 100:

```
row = 16·(e >> 7) + (t if t < 12; otherwise 12 + t mod 4)
k   = (0 if t < 8; otherwise (t − 8) >> 2) − ESTRECHAR[row]
```

The run is processed in blocks of 128 errors or whatever is left. If `k ≥ 10`, each block starts with `q·k / 32` words that hold the low bits, `k` per error, where `q` is the number of errors in the block. Then, for each couple `i` in the block, with state `i mod 4` (or the only one):

1. The low bits `b0` and `b1`, of `k` bits: if `k < 10`, they are the lowest `2k` bits of the state, which is shifted `2k` places to the right **without renormalizing**; if not, they come from the block's words.
2. `w = draw(state, P[row], 12)`. The high parts of the two errors are `w mod 16` and `w >> 4`.
3. If `w = 255`, it is an escape: one word is read, and the high parts are its low 16 bits and its high 16 bits.
4. Each error is `zigzag⁻¹((high·2^k + low) mod 2^32)`.

## 7. Loose data

When the errors end, bits 31 and up of each state must be worth exactly 1. The low 31 bits of each one hold data. A bit string is formed: 31 from state 0, 31 from state 1 and so on, and then the words left in the unit. From it, the following is read in order:

1. For each channel: one bit and, if it is 1, five bits with `des`, the number of common zero bits; otherwise `des = 0`. Four bits with `qc`. One bit and, if it is 1, two bits with the order of the **fixed predictor** minus one.
2. Three bits that choose the number of taps of the cross-channel filter: 0, 1, 3, 5, 7, 9, 13 or 17.
3. If it is not 0: four bits with `d` and one coefficient per tap. Each coefficient is Exp-Golomb: `g` zeros (up to 19), a one and `g` bits with value `v`; it is worth `zigzag⁻¹(2^g + v − 1)`.
4. The starts of each channel (§8), those of channel 0 first.

The fixed predictor is only valid with a single leaf of order 0 and `nn > 8`.

## 8. From errors to signal

### 8.1 Cross-channel filter

If there are taps, the source channel `a` is 0, or 1 with bit 3 of `mode`; `b` is the other. With `m = taps >> 1` and for `i` from `cold` to `nn − 1`:

```
v    = (2^d >> 1) + Σ_j coef[j] · a[i + j − m]        outside the channel, a is 0
v    = s32(v) if bit 6 of mode is set
b[i] = s32(b[i] + (v >> d))
```

`cold` is the largest of the orders of the first leaf and the fixed orders of both channels. The errors are used exactly as read, before any prediction.

### 8.2 Fixed predictor

The first `order` values are read from the loose data, 25 signed bits each. The others add the prediction of order 1 to 4: `y₁`; `2y₁ − y₂`; `3y₁ − 3y₂ + y₃`; `4y₁ − 6y₂ + 4y₃ − y₄`, where `yⱼ` is the sample `j` places back. Everything modulo `2^32`.

### 8.3 From indices to coefficients

The reflection of an index `q` is `REFLEXION[|q|]` with the sign of `q`. They are added one at a time. With `k` coefficients already formed and a reflection `c`:

```
a'[i] = a[i] − ((c·a[k−1−i] + 2^20) >> 21)     for i from 0 to k − 1
a'[k] = c
```

If any does not fit in 32 signed bits, the unit is invalid.

### 8.4 Leaves

A channel's leaves are consecutive, and each uses the samples of the previous one as history.

**Start**, only in the first leaf, for `i` from 0 to order − 1. The extra bits are derived from back to front: `extra[k] = min(24, (Σ_{j ≥ k} GANANCIA[|q_j|] + 128) >> 8)`.

```
v    = y[i]·2^extra[i] + extra[i] bits from the loose data
y[i] = s32(v + ((2^20 + Σ_{j<i} a[j]·y[i−1−j]) >> 21))
```

with the `i` coefficients formed so far; only then is reflection `i` added.

**The rest.** If `qc = 0`:

```
y[i] = s32(y[i] + ((2^20 + Σ a[j]·y[i−1−j]) >> 21))
```

If `qc > 0`, the coefficients are rounded, `f[j] = (a[j] + 2^(20−qc)) >> (21 − qc)`, and the sum is taken in 32 bits:

```
y[i] = s32(y[i] + (s32(2^(qc−1) + Σ f[j]·y[i−1−j]) >> qc))
```

When the channel ends, each sample is multiplied by `2^des`.

## 9. Output

With `u` and `v` as channels 0 and 1:

| Basis | Left | Right |
|---:|---|---|
| 0 | `u` | `v` |
| 1, mid and difference | right + `v` | `u − (v >> 1)` |
| 2, left and difference | `u` | `u − v` |
| 3, difference and right | `u + v` | `v` |

The low 16 or 24 bits are kept. The WAV is assembled as in [FORMAT-COMPACT.md §12](FORMAT-COMPACT.md#12-pcm-and-wav).

## 10. Integrity

Each unit has its CRC, which also covers its number: a unit that is damaged or out of place is detected without affecting the others. There is no CRC of the complete audio. The readers in this repository stop at the first invalid unit.

## 11. What has been verified

The Python reader and `junco leer` gave the same WAV, byte for byte, in **1,030 cases**: 560 from synthetic signals and 470 from excerpts of 4 to 18 seconds of 36 tracks, with the `minimo`, `normal` and `fuerte` profiles, plus the two compact ones. There are 16- and 24-bit files, with and without tags. These were exercised: empty, constant and literal units; one and four states; the four bases; leaves split at the first two levels; runs with and without separate bits, at zero and with escape; the four fixed predictors; the seven tap counts of the cross-channel filter, in both directions; and 32- and 64-bit filters. Level 2 of the tree does not appear with `N = 2048`: leaves of 512 no longer split. The `rapido` and `medio` profiles write the same format and are tested with the C++ reader.

`make probar-formato` repeats the synthetic part. With music: `python3 pruebas/formato.py . TEMP_FOLDER FLAC_FOLDER`.

## Annex A. Tables

They are in [UNIT-TABLES.txt](UNIT-TABLES.txt), one per line; `16x256` is 256 values equal to 16. The names are the ones the code uses: `LARGO` is the run length, `ESTRECHAR` the narrowing of `k`, `REFLEXION` the reflections, `GANANCIA` the gain and `ORDEN` the order. `LARGO` and `DELTA` add up to 2048. `ORDEN`, `Q0` to `Q47` and `P0` to `P31` add up to 4096. The CRC-32 of the 8,192 values of `P0` to `P31`, written in order as `u16`, is `0xC4656E64`; that of the 4,080 of `Q0` to `Q47`, `0x7A974A92`.

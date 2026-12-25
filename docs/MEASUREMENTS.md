# Measurements

Everything measured to compare Junco with other compressors, with its conditions and its gaps. The data is in [datos/](../datos), and the tables are rebuilt with `python3 herramientas/graficos.py tablas`.

- [Part 1](#part-1-junco-units): Junco Units against FLAC.
- [Part 2](#part-2-junco-compact-and-the-33-compressors): Junco Compact against 32 other compressors.

There are three sets of tracks, and they are never mixed:

- **Development:** 67 tracks, used to make choices. They favor Junco, because it was tuned on them.
- **Confirmation:** 45 tracks that were not used to choose anything in the unit format. They had previously been used to confirm another Junco variant.
- **The test:** 36 new tracks, measured only once, with the compact format.

Paths that start with `AudioCompression/` belong to the laboratory where the research was done. They are not part of this repository.

## Terms

- **Instructions and cycles per pair:** how much work the processor does for each pair of samples, one left and one right. Instructions barely vary between runs; cycles are closer to time.
- **ns per pair:** nanoseconds of processor time per pair. Multiplied by 0.159, it gives the seconds for one hour of music at 44.1 kHz.
- **Ratio:** one side's figure divided by the other's. 0.42 means it costs 42%.
- **SIMD:** instructions that process several numbers at once. NEON is the one on ARM processors, like this Mac's.
- **95% interval:** the tracks are redrawn with repetition 10,000 times to see the range where the result falls. It shows how much depends on which tracks happened to be chosen.

# Part 1. Junco Units

## The confirmation

Rule written before measuring, on 25 December 2026: it passes if the audio comes back exact on all 45 tracks and Junco normal wins on size, instructions and memory, both encoding and decoding. Opponent: `flac -8` 1.5.0, without MD5, padding or a seek table. One thread, NEON, Apple M5 Max. **It passed.**

| Junco / FLAC -8 | Average | Worst track | Tracks lost |
|---|---:|---:|---:|
| Size | 0.979 | 0.999 | 0 |
| Instructions to encode | 0.435 | 0.515 | 0 |
| Cycles to encode | 0.403 | 0.495 | 0 |
| Memory to encode | 0.828 | 0.846 | 0 |
| Instructions to decode | 0.675 | 0.790 | 0 |
| Cycles to decode | 0.642 | 0.755 | 0 |
| Memory to decode | 0.810 | 0.820 | 0 |

Added together, the 45 take 1.68% less space than in FLAC. Track by track: [confirmacion_unidades.csv](../datos/confirmacion_unidades.csv). The worst one on size wins by one thousandth: the sign is firm on these tracks, but does not guarantee others.

## The frontier against the nine FLAC levels

67 development tracks, one thread, FLAC without MD5 ([unidades_desarrollo.csv](../datos/unidades_desarrollo.csv)).

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="graficos/frontera-unidades-oscuro.svg">
  <img src="graficos/frontera-unidades-claro.svg" alt="Size against instructions to encode. Junco's five profiles sit below and to the left of FLAC's nine levels.">
</picture>

| | Size against FLAC -8 | Instructions per pair | Cycles per pair | Instructions, no SIMD | Cycles, no SIMD |
|---|---:|---:|---:|---:|---:|
| **minimo** | +2.60% | 100 | 30 | 190 | 60 |
| **rapido** | +0.17% | 114 | 34 | 205 | 64 |
| **medio** | −1.25% | 159 | 45 | 292 | 92 |
| **normal** | −1.88% | 329 | 85 | 561 | 167 |
| **fuerte** | −2.03% | 500 | 130 | 998 | 270 |
| FLAC -0 | +10.22% | 168 | 57 | 229 | 71 |
| FLAC -1 | +7.61% | 178 | 59 | 256 | 78 |
| FLAC -2 | +7.23% | 201 | 63 | 332 | 97 |
| FLAC -3 | +4.71% | 193 | 60 | 322 | 93 |
| FLAC -4 | +1.48% | 209 | 63 | 375 | 107 |
| FLAC -5 | +1.05% | 283 | 82 | 590 | 163 |
| FLAC -6 | +0.73% | 424 | 118 | 991 | 268 |
| FLAC -7 | +0.10% | 474 | 132 | 1,128 | 317 |
| FLAC -8 | 0 | 786 | 209 | 2,114 | 598 |

| Tracks, out of 67, with some profile that is smaller and takes less work | -0 | -1 | -2 | -3 | -4 | -5 | -6 | -7 | -8 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Instructions | 67 | 67 | 67 | 67 | 67 | 67 | 67 | 67 | 67 |
| Cycles | 67 | 67 | 67 | 67 | 67 | 67 | 67 | 67 | 67 |
| Instructions, no SIMD | 67 | 67 | 67 | 67 | 67 | 67 | 67 | 67 | 67 |
| Cycles, no SIMD | 67 | 67 | 67 | 67 | 67 | 67 | 67 | 67 | 67 |

"No SIMD" compares the two programs compiled without vector instructions, on the same Mac.

**On x86 it does not fully hold.** With 12 tracks and Rosetta, Apple's translator, against `-0`, `-1` and `-2` only 6 to 8 of the 12 have a profile that wins on everything; from `-3` on, all 12 win. This is indicative: it does not replace a PC.

## Decoding

Junco normal against `flac -d` without MD5, 67 development tracks, laboratory program.

| | Average | Worst track |
|---|---:|---:|
| Instructions, NEON | 0.742 | 0.895 |
| Cycles, NEON | 0.732 | 0.844 |
| Instructions, no SIMD | 0.745 | 0.812 |
| Cycles, no SIMD | 0.896 | 0.981 |

## Opening and seeking

| Bytes to download, average | Junco Units | FLAC -8 | Tracks where Junco wins |
|---|---:|---:|---:|
| Start playing | 6,166 | 6,570 | 67 of 67 |
| Jump to a point | 17,420 | 23,760 | 67 of 67 |
| Worst jump in each track | 22,409 | 30,184 | 67 of 67 |

"Start playing" and "jump" are the bytes that cover 4,096 pairs. In FLAC, they are the whole frames that touch that stretch. Both are told for free where the point is. This was measured with the same format and an earlier encoder ([unidades_acceso.csv](../datos/unidades_acceso.csv)).

This repository does not yet have an index in the file: the reader builds it when opening, by walking through the unit lengths. On a disk that is immediate; over a network, the index would have to be added.

A damaged byte makes one unit of 2,048 pairs unusable; in FLAC, a frame of 4,096. The readers in this repository stop there and do not go on with the rest.

## The program in this repository

The figures above are from the laboratory program. The one here adds a library, tags and both formats. On six development tracks and ten cases it wrote **the same bytes**, at this cost:

| | Against the laboratory's | Memory | FLAC -8 memory |
|---|---:|---:|---:|
| Encode, instructions | 1.001 to 1.027 | 2.14 to 2.28 MiB | 2.33 to 2.36 MiB |
| Decode, instructions | 1.004 to 1.017 | 1.95 to 2.00 MiB | 2.00 to 2.03 MiB |

The memory advantage when decoding is almost a tie, because the full program is larger than the bare decoder. The rest does not change.

Without SIMD, on eight tracks against FLAC -8 without MD5, this program encoded with 0.28 of the instructions and 0.29 of the cycles, and decoded with 0.74 and 0.85. It won on all eight.

## Against the compact format

On the 67 tracks, normal takes 5.35% more space than compact; compact takes 6.86% less than FLAC -8 and normal 1.88% less. By track, the median is 1.8% more and the worst 75%, a piece of loop-based music. Normal wins on only one track.

## Where it loses

FLAC is smaller on silence, constant values, pure noise, some 24-bit synthetic tones and very short clips. The cause is the 12-byte header of each unit. The differences are a few bytes per unit.

# Part 2. Junco Compact and the 33 compressors

In this part the profiles are named as in the current program: `compacto` was called "normal" when the test was run, and `compacto-fuerte`, "strong".

## Test protocol

It was written before encoding or measuring any of the 36 tracks (`AudioCompression/28_confirmacion/PROTOCOLO.md`).

- **Tracks:** 36 from 36 artists, nine genres, 18 at 16 bits and 18 at 24; 29 at 44.1 kHz and 7 at 48. They add up to 152 minutes and 2.1 GB of WAV. They were drawn at random from archive.org's `netlabels` collection, all under Creative Commons licenses or in the public domain. The list is in [manifiesto.csv](../datos/manifiesto.csv).
- **One pass.** Nothing was chosen or changed afterwards, and no track was discarded. The drawing rule was adjusted three times during the download to avoid repeating artists, before measuring.
- **Times:** one thread, seven rounds in random order. In each round, the time for the 36 tracks is added up and divided by the opponent's; the median of the seven is used. The size of the process environment, which can alter times, was also randomized.
- **Exactness:** each file was decoded with six decoders and compared sample by sample with the original.
- **Machine:** 18-core Apple M5 Max, macOS 26.6.2.
- **FLAC:** version 1.5.0, with `-8 -j1 --no-padding --no-seektable`.

## Requirements and result

| | Requirement | Compact | Compact Strong |
|---|---|---:|---:|
| C1 | Identical audio | yes, 216 decodes | yes, 216 decodes |
| C2 | Saving against Junco 1; the low end of the interval must exceed 0.25% (compact) or 0.40% (compact-strong) | 0.668% [0.482 to 0.871] | 1.079% [0.780 to 1.398] |
| C3 | Positive saving at 16 and at 24 bits | 0.742 and 0.628% | 1.221 and 1.003% |
| C4 | Decode: up to 1.00 of Junco 1 | 0.9971 [0.9858 to 1.0001] | **1.0046** [0.9954 to 1.0094] |
| C5 | Encode: up to 1.50 of Junco 1 | 1.319 | not applicable (2.441) |
| C6 | Encode: up to 1.00 of FLAC -8 | 0.419 | 0.775 |
| C7 | Encode, worst track: up to 1.20 of FLAC -8 | 0.654 | 1.140 |
| C8 | Decode without SIMD: up to 1.00 of FLAC -8 | not valid | not valid |
| | **Verdict** | **passes C1 to C7** | **fails C4** |

**C8 was withdrawn on 25 December 2026.** It had given 0.841 and 0.847, but Junco's "non-SIMD" variant kept vector instructions and FLAC's did not. The comparison favored Junco ([details](#with-and-without-simd)).

In C2 the brackets are the 95% interval; in C4, the minimum and maximum of the seven rounds.

C4 is a tie for both profiles. When tracks are redrawn, the ratio goes from 0.983 to 1.013 in compact and from 0.989 to 1.020 in compact-strong. It would be wrong to say that one decodes faster than Junco 1 or that the other decodes slower.

## Against FLAC -8

| | Compact | Compact Strong | Junco 1 |
|---|---:|---:|---:|
| Saving, 32 tracks without the repetitive ones | **5.918%** | 6.267% | 5.307% |
| Saving, 36 tracks | 12.864% [6.49 to 20.44] | 13.224% [6.87 to 20.78] | 12.278% |
| Saving, median of the 36 tracks | 7.775% | 8.017% | 6.838% |
| Encode | 0.419 | 0.775 | 0.318 |
| Encode, FLAC without MD5 | 0.484 | 0.896 | |
| Decode | 0.436 | 0.440 | 0.437 |
| Decode, FLAC without MD5 | 0.662 | 0.668 | 0.663 |

FLAC computes an MD5 fingerprint of the audio when encoding and checks it when decoding. Junco uses a lighter check. That is why both comparisons are given.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="graficos/por-obra-oscuro.svg">
  <img src="graficos/por-obra-claro.svg" alt="Junco Compact's saving against FLAC -8 on each of the 36 test tracks, from 59.3 to 0.3%.">
</picture>

The four repetitive tracks are `g21_24_experimental_2`, `g21_24_clasica_2`, `g21_24_electronica_2` and `g21_16_hiphop_1`. The decision to separate them was made after seeing the results, on noticing that they inflated the total. That is why both figures are reported and the lower one is used as the headline.

## The 33 compressors

Size as a percentage of the WAV; times in ns per pair. The first half of the table uses the 32 tracks without the repetitive ones, and the second all 36. This project's own are in bold. The exact options are in [compresores.csv](../datos/compresores.csv).

| Compressor | Size without the 4 | Encode | Decode | Size, 36 tracks | Encode | Decode | Rounds |
|---|---:|---:|---:|---:|---:|---:|---:|
| **Arco 1** | 51.53% | 158.2 | 15.5 | 47.28% | 155.0 | 15.6 | 1 |
| **Junco Compact Strong** | 52.21% | 34.0 | 7.7 | 48.04% | 34.9 | 7.9 | 7 |
| **Junco Compact** | 52.40% | 18.6 | 7.7 | 48.24% | 18.9 | 7.8 | 7 |
| **Junco 1** | 52.74% | 13.9 | 7.7 | 48.56% | 14.3 | 7.8 | 7 |
| OptimFROG 10 | 52.78% | 1,430.2 | 857.6 | 52.38% | 1,430.8 | 857.3 | 1 |
| OptimFROG 6 | 53.42% | 389.0 | 262.6 | 53.00% | 389.1 | 262.2 | 1 |
| TAK-X 2 | 53.76% | 4,626.2 | 52.9 | 53.41% | 4,607.3 | 52.9 | 1 |
| Tola archive | 53.91% | 965.7 | 969.7 | 53.57% | 966.5 | 970.3 | 1 |
| Tola | 54.17% | 42.7 | 49.7 | 53.85% | 42.8 | 49.5 | 7 |
| OptimFROG 2 | 54.35% | 155.4 | 112.0 | 53.91% | 156.0 | 111.9 | 1 |
| Tola fast | 54.48% | 29.2 | 39.1 | 54.14% | 29.4 | 38.9 | 7 |
| TAK 0 (TAKX) | 54.55% | 2,883.5 | 23.0 | 54.29% | 2,886.1 | 23.2 | 1 |
| MPEG-4 ALS b | 54.55% | 554.5 | 88.5 | 54.15% | 554.5 | 88.7 | 1 |
| WavPack -hhx6 | 55.00% | 4,679.5 | 71.6 | 54.71% | 4,708.8 | 71.0 | 1 |
| MPEG-4 ALS z3 | 55.00% | 941.5 | 921.1 | 54.49% | 942.8 | 922.3 | 1 |
| flaco -10 | 55.21% | 468.3 | 16.7 | 54.84% | 457.8 | 17.3 | 1 |
| FLAC -8 | 55.70% | 44.1 | 17.5 | 55.36% | 45.0 | 17.8 | 7 |
| flaco -8 | 55.72% | 31.7 | 13.9 | 55.40% | 31.7 | 14.2 | 7 |
| FLAC -5 | 56.23% | 20.4 | 17.4 | 55.91% | 20.6 | 17.7 | 7 |
| Monkey's 4000 | 56.64% | 73.6 | 78.5 | 56.04% | 73.7 | 78.7 | 7 |
| Monkey's 5000 | 57.06% | 266.6 | 245.2 | 56.39% | 267.2 | 246.3 | 1 |
| Monkey's 3000 | 57.09% | 41.6 | 48.7 | 56.54% | 41.6 | 48.9 | 7 |
| SRLA 6 | 57.19% | 971.4 | 24.8 | 56.77% | 966.9 | 24.7 | 1 |
| Monkey's 2000 | 57.43% | 38.5 | 44.6 | 56.85% | 38.5 | 44.7 | 7 |
| SRLA 4 | 57.68% | 60.3 | 22.1 | 57.22% | 60.2 | 22.1 | 7 |
| WavPack -hh | 57.89% | 71.7 | 72.2 | 57.49% | 71.4 | 71.5 | 7 |
| WavPack | 58.55% | 37.4 | 42.3 | 58.19% | 37.5 | 42.3 | 7 |
| Monkey's 1000 | 58.87% | 29.6 | 34.9 | 58.33% | 29.6 | 35.1 | 7 |
| TTA | 59.14% | 18.4 | 13.1 | 58.49% | 18.5 | 13.2 | 7 |
| WavPack -f | 60.97% | 27.9 | 32.7 | 60.38% | 28.0 | 32.9 | 7 |
| Dana 0 | 61.18% | 111.2 | 76.5 | 60.84% | 111.8 | 76.7 | 1 |
| TAK-X 0 | 61.72% | 124.5 | 28.7 | 61.30% | 124.8 | 29.1 | 1 |
| ALAC (FFmpeg) | 61.89% | 55.0 | 47.1 | 61.45% | 55.1 | 47.3 | 7 |

**The "Rounds" column matters.** Those marked 1 are slow: they were measured once and with three processes at a time, so their time is approximate. Arco 1 is among them. OptimFROG only exists for Macs with Intel processors and ran under Rosetta, which makes it slower than it would be.

### The frontier

A compressor is on the frontier if no other is both the same size or smaller and as fast or faster, and better on at least one of the two.

| | 36 tracks | Without the 4 | 16-bit only | 24-bit only |
|---|---|---|---|---|
| Encoding | this project's four | all four | all four | all four |
| Decoding | this project's four | all four | Arco 1 and the two compacts | all four |

When decoding, the three Juncos are within 1% of each other: whether each one appears on the frontier depends on noise. What is firm is that no outside compressor measured gets in. The closest when decoding is TTA, which takes 1.7 times as long as compact.

The unit format **was not measured** against these 29 outside compressors or on these 36 tracks, so it does not appear on this frontier.

### Where others win

- OptimFROG 10 produces a smaller file than Junco Compact on 22 of the 36 tracks. On 20 it is also the smallest of all the outside ones; Junco Compact beats them all on 14.
- On the 16-bit tracks, without the repetitive one, OptimFROG 10 takes 1.2% less space than compact in total. On the 36 tracks, it takes about 76 times as long as compact to encode and 110 to decode.
- TTA encodes in 0.99 of compact's time, with files 12.9% larger, on the 32 tracks without the repetitive ones. On all 36, in 0.98.

## With and without SIMD

**What was previously published as "without SIMD" for this format is not valid.** When that variant was compiled on the Mac, parts of the codec kept using NEON: the program had about 19,500 vector instructions, and the FLAC it was compared with had almost none. The files and their exactness are not affected; the times are. All those ratios were withdrawn. There is no valid measurement of compact without SIMD.

One sign that it matters: on eight tracks, even with that help, compact decoded with 0.69 to 1.24 of the cycles of FLAC -8 without MD5. So without SIMD it loses on decoding in some. In the unit format, that variant is clean.

### Final program

This is the laboratory's (`AudioCompression/35_junco_universal`), from which this repository's code comes. Development tracks, seven rounds ([programa_final.csv](../datos/programa_final.csv)). SSE2, the variant for any 64-bit PC, ran under Rosetta and is indicative.

| Against FLAC -8 when encoding | NEON | SSE2 |
|---|---:|---:|
| Compact | 0.491 | 0.546 |
| Compact, worst track | 0.81 | 0.91 |
| Compact Strong | 0.911 | 0.933 |
| Compact Strong, worst track | 1.93 | 1.88 |

| ns per pair, compact | NEON | SSE2 |
|---|---:|---:|
| Encode | 20.5 | 40.8 |
| Decode | 7.4 | 18.0 |

The x86 FLAC in these measurements was compiled without detecting SSE or AVX, which could put it at a disadvantage. It was repeated on three tracks with a properly compiled one: when encoding, Junco's cycles went from between 0.39 and 0.61 of FLAC's to between 0.35 and 0.58, and when decoding, from between 0.60 and 0.75 to between 0.59 and 0.73. The conclusion does not change, but the figures in the table are with the old FLAC.

The three variants wrote the same file on the 67 tracks, and all 1,072 compact decodes gave the exact audio.

### Eight threads

Eight tracks, wall-clock time, against Junco 1 with eight threads. Nothing was decided by this.

| | Compact | Compact Strong | FLAC -8 |
|---|---:|---:|---:|
| Encode | 1.18 | 2.29 | 1.72 |
| Decode | 1.04 | 1.03 | 9.16 |

FLAC does not split decoding across threads.

## Memory

Peak memory when encoding, one thread, 67 development tracks ([memoria_final.csv](../datos/memoria_final.csv)). In MiB: median track and worst track.

| | NEON | SSE2 |
|---|---:|---:|
| Compact, before | 96.9 and 811.2 | 100.4 and 815.3 |
| **Compact, final** | **17.5 and 25.8** | 21.3 and 28.3 |
| Compact Strong, final | 22.2 and 46.8 | 26.7 and 56.1 |
| FLAC -8 | 2.3 and 2.4 | 4.2 and 4.2 |

A 180-minute track uses 20.9 MiB with compact. Using less memory costs 5 to 10% more time.

In the test, with the previous program and four tracks, compact used 185 to 239 MiB to encode and 8 to 45 to decode ([memoria_examen.csv](../datos/memoria_examen.csv)). When decoding, some tracks with repeated passages reach 72.

## Size only: HALAC, official TAK and LA

These are Windows programs. They were run under emulation, so the size is valid and the speed is not. The tracks are from development, which favors Junco.

| | Tracks | Size against Junco Compact | Junco Compact smaller on |
|---|---:|---:|---:|
| HALAC 1.11.0, level 8 | 67 | 2.9% larger | 36 of 67 |
| — 24-bit only | 29 | 0.4% larger | 13 of 29 |
| TAK 2.3.3, `-p4m` | 61 | 4.1% larger | 59 of 61 |
| LA 0.4, `-high` | 21, all 16-bit | 7.0% larger | 11 of 21 |

At 24 bits, HALAC wins on more tracks than Junco. It is the comparison most likely to change the frontier, because it is a program designed to be fast.

Source: `AudioCompression/23_g19/resultados/pc/`, against the files in `AudioCompression/35_junco_universal/resultados/bytes.csv`.

## What is missing

- **Speed on a real PC,** with Windows or Linux. On GitHub's Linux machines the tests pass with clang; with g++ the audio is exact, but 24-bit compact files differ from the reference.
- **Junco Units against the outside compressors** that are not FLAC.
- **Junco Compact without SIMD,** with a properly compiled variant.
- **The speed of HALAC, official TAK and LA.** TAK is in the table through TAKX, another implementation, which does not represent the original's speed.
- OptimFROG without emulation.
- The slowest levels of TAKX and Dana. TAKX 2 in TAK format and Sac were run on only eight tracks, for reference and outside the frontier.
- Shorten and MPEG-4 SLS.
- FLAC -5 without MD5, which probably encodes faster than Junco Compact.
- **Repeating the times with this repository.** It was checked that with compact, on five tracks, it writes the same bytes as the laboratory's final program, with similar times. The full test was not repeated.

## How much to trust this

- **The saving against Junco 1 is firm in sign and small in size.** No track grew. Without the five that gain the most, compact stays at 0.574%. There are two tracks of doubtful origin (`g21_24_folk_2` and `g21_24_rock_2`); without them it gives 0.650%.
- **The saving against FLAC depends heavily on the music.** The interval with the 36 tracks goes from 6.5 to 20.4%.
- **Times against FLAC are stable on this machine:** between rounds, the encoding ratio went from 0.418 to 0.420. On another machine they may change.
- **The 36 tracks are used up.** If anything is adjusted by looking at their results, new tracks are needed to confirm again.

## Data files

File and column names are in Spanish.

| File | Contents |
|---|---|
| [confirmacion_unidades.csv](../datos/confirmacion_unidades.csv) | Units: the 45 confirmation tracks, bytes and ratios against FLAC -8 |
| [unidades_desarrollo.csv](../datos/unidades_desarrollo.csv) | Units: 67 tracks, five profiles and nine FLAC levels; bytes, instructions and cycles |
| [unidades_acceso.csv](../datos/unidades_acceso.csv) | Bytes to open and jump, and size of the compact files, on the 67 |
| [frontera.csv](../datos/frontera.csv) | Size and times of the 33, on the 36 tracks |
| [compresores.csv](../datos/compresores.csv) | Name, version and options |
| [bytes_por_obra.csv](../datos/bytes_por_obra.csv) | Bytes of each track with each compressor |
| [tiempos_por_obra.csv](../datos/tiempos_por_obra.csv) | Processor time of each track and round, in ns |
| [tiempos_rutas.csv](../datos/tiempos_rutas.csv) | The same for NEON, scalar and SSE2, and for FLAC without MD5. Junco's "escalar" rows are not valid: see above |
| [memoria_examen.csv](../datos/memoria_examen.csv), [memoria_final.csv](../datos/memoria_final.csv) | Peak memory |
| [programa_final.csv](../datos/programa_final.csv) | Times of the final program |
| [camino.csv](../datos/camino.csv), [aportes.csv](../datos/aportes.csv) | What each part contributed |
| [manifiesto.csv](../datos/manifiesto.csv) | The 36 tracks: title, artist, license, origin and fingerprint of the original file |

`graficos.py` recomputes the frontier from the per-track bytes and times, and stops if it does not match `frontera.csv`.

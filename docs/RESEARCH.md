# Research

What was tried on the way to Junco, what stayed and what was ruled out, with the number that decided it and the folder that holds the details.

The research was directed by [Lautaro Barceló](https://github.com/lauutt), with AI agents carrying out the experiments. The folders belong to the `AudioCompression/` laboratory, which is not part of this repository. The `radar/` notes are in the folder next to it. Technical terms are explained in [HOW-IT-WORKS.md](HOW-IT-WORKS.md), and the final test in [MEASUREMENTS.md](MEASUREMENTS.md).

There are two stages. The first ended in the **compact** format; the [second](#second-stage-beating-flac-at-everything), in the **unit** format, which is the default. In the first, "normal" and "strong" are the profiles now called `compacto` and `compacto-fuerte`.

## The guiding idea: petals

One petal of a rose resembles another without being the same petal. Choruses, verses and motifs do the same: they come back, played a little differently. On 22 December 2026, Lautaro Barceló proposed using that resemblance as the backbone of the research: have the encoder find the passage that returns, predict it from an "ideal petal", and store only the difference. The codec was named PETAL after it.

The idea was tested in several forms:

| Question | Result | Folder |
|---|---|---|
| Can a motif be recognized when the tempo or the performance changes? | Yes, the notes can. But it saves no bytes: the melody matches and the waveform does not | `19_g15`, `20_g16` |
| Does an earlier passage help predict the waveform? | 2.67% smaller in total over 112 development tracks, with almost all of it concentrated in some of them. The median track gained 0.02% | `23_g19` |
| Which music benefits? | 8.91% in the quarter of the tracks with the closest repetition; 0.30% in the quarter with the least | `23_g19` |
| Is an ideal petal better than a copy? | Yes. Combining up to five earlier appearances with adjustable weights accounted for 28.94% of the bytes saved, compared with one unadjusted copy | `23_g19` |

So repetition is worth a lot in loop-based music and almost nothing in a live performance. It became the memory of repeated passages in the compact format. The unit format gave it up in exchange for cheap seeking.

## How to read the numbers

- A positive **saving** is a smaller file. What it is compared with is always stated.
- Times are ratios: 0.90 is 10% faster.
- Percentages in different rows **cannot be added or compared** without checking the reference and the tracks: they change from one test to another.
- **Development** tracks are the ones used to make choices; a result there is optimistic. **Validation** is 13 separate tracks that were gradually used up. The **test** is 36 new tracks, measured once.
- "Cutoff" is the minimum set before measuring.
- **The "non-SIMD" or "scalar" times of the first stage are not valid.** It was later found that this Junco variant kept vector instructions while FLAC's did not ([MEASUREMENTS.md](MEASUREMENTS.md#with-and-without-simd)). They are kept here because they drove decisions at the time.

## The generations, 1 to 19

The initial question was whether a waveform shared by all songs could save space. The answer was no. The path led to what does work.

| Generation | What it tried | Result | Folder |
|---|---|---|---|
| G1 | A learned waveform, common to all files | The control **without** the waveform explained 99.36% of the saving against FLAC | `02_generacion_1` |
| G2 | A table that generates filters | An ordinary filter fitted per section took 121,398 bytes less than the table | `03_generacion_2` |
| G3 | A mix of waveform and filters | 0.067% over G2's filters; almost nothing came from the waveform | `05_generacion_3` |
| G4 and G5 | Correction every 16 samples, with and without a neural network | 0.95% smaller than FLAC -8; without the network it was almost the same | `07_g4`, `09_g5` |
| G6 | Twelve reversible transforms with a selector | 0.626% smaller than FLAC -8 | `10_g6` |
| G7 | Choosing the transform with a network trained with JEPA | Worse than G6 | `11_g7` |
| G8 | Tracking an instrument's harmonics | 2.00% on solo instrument takes, with slower decoding | `12_g8` |
| G9 and G10 | Harmonics in full songs and with separate stems | 0.123 and 0.127%: in a mix it almost disappears | `13_g9`, `14_g10` |
| G11 | Predicting one channel from the other | 0.740%, decoding 39.1% slower | `15_g11` |
| G12 | Giving the decoder the error scales for free | Ideal ceiling of 1.417%; once they were paid for, the file grew by 0.508% | `16_g12` |
| G13 | Predicting odd samples from even ones | 0.401% without a network and 0.385% with one; the cutoff was 5% | `17_g13` |
| G14 | Rebuilding octaves from low to high with JEPA | 1.106% **larger**; the direct predictor saved 0.708% | `18_g14` |
| G15 and G16 | Recognizing a motif even if the tempo or version changes | It recognizes the notes but saves no bytes: the melody matches and the waveform does not | `19_g15`, `20_g16` |
| G17 | Standard FLAC with a longer encoding search | 0.131%, at six times the time | `21_g17` |
| G18 | Detecting unused amplitude levels | 1.71% in total; all of it came from two concerts | `22_g18` |
| G19 | Octaves, repeated passages, levels, prediction and rANS in its own format | **Junco 1 and Arco 1** | `23_g19` |

There was also a branch on lossy neural codecs (`06_pareto`). It is not comparable: there, the audio changes.

**Junco 1** was tested on 31 held-out tracks: 8.64% smaller than FLAC -8 (95% interval: 5.18 to 12.99), 30 of 31 files smaller, 2.95 times faster to encode and 2.13 to decode, on one thread (`23_g19/resultados/panel/g19-1/JUNCO.md`). **Arco 1** is the profile that seeks the smallest file and accepts taking much longer.

## Where there was room left

Before going on, Junco 1's files were taken apart (`25_margen`, 80 tracks).

| Part | Share of the file |
|---|---:|
| Prediction errors | 99.6% |
| — including the low bits stored uncompressed | 74.2% |
| Everything else: parameters, references, maps and headers | 0.38% |

The figures come from the report and are rounded. An ideal coder for the same errors would save at most 0.51%. That set the direction: predict better, and do it in the encoder so as not to burden the decoder.

## What was adopted

Savings and encoding time against Junco 1, each part **on its own**, on 67 development tracks and one round ([aportes.csv](../datos/aportes.csv)). They do not add up: several exploit the same thing. The cumulative path is in [camino.csv](../datos/camino.csv).

| Part | Saving | Encode | Decode | In | Folder |
|---|---:|---:|---:|---|---|
| Faster autocorrelations (the calculations before the predictor) | 0.001% | 0.910 | 1.001 | normal and strong | `26_carriles` |
| Tree of halves | 0.253% | 1.049 | 0.967 | normal and strong | `32_fractal` |
| Orders of both channels chosen together; includes the tree | 0.393% | 1.229 | 0.983 | normal and strong | `33_escritor` |
| Optimal rANS cuts | 0.129% | 1.023 | 1.001 | normal and strong | `31_cortes`, `33_escritor` |
| Longer passage search, with a cap on the work | 0.144% | 1.213 | 1.005 | strong | `25_margen`, `33_escritor` |

The second fitting pass, in strong only, adds 0.086 points: without it strong stays at 0.654%, and with it reaches 0.740%.

### Where each one came from

Three came from directions Lautaro Barceló asked to explore, away from the usual audio literature:

- **The tree** came from an exploration of **fractals**. In validation it saved 0.242% and shrank 12 of 13 tracks. It is not an invention: MPEG-4 ALS already split blocks this way.
- **The joint choice** came from reviewing **JEPA**. The network was no use, but the analysis showed that the decoder pays for the higher of the two channels' orders and that nobody was charging for it.
- **The cuts** came from a search through **Chinese mathematics**, in an idea from programming contests: count pieces and subtract them together. In an early probe it improved 38 of 38 tracks. It had failed an earlier time cutoff (2.55 ns against 2.0) and went in later, under a different budget.

### What does not change the size but is needed

| Work | Result | Folder |
|---|---|---|
| Fast decoder without SIMD | 0.745 of the previous time in scalar and 0.728 in SSE2; went from 1.17 to 0.87 of FLAC -8 in scalar | `30_universal` |
| Fast encoder without SIMD | From 1.171 to 0.467 of FLAC -8; with a single file, 0.440 | `34_escritor_universal` |
| The same file on every machine | 160 of 160 cases; size ±0.001%; on NEON it encodes 14% slower | `34_escritor_universal` |
| A single program with little memory | From 811 to 26 MiB on the worst track | `35_junco_universal` |

## What was ruled out

### Neural networks

| Idea | Number | Reason | Where |
|---|---|---|---|
| A large network that predicts, to be shrunk later | 1.71% over Junco 1 [1.39 to 2.07], 2.34 million parameters | The cutoff was 3%. It is the ideal size, without a codec that writes it, and its speed was not measured | `24_g20` |
| JEPA in the encoder or the decoder | Between −0.002 and +0.022% | It learns to recognize the context, and that is not bytes. Even with the right answer in hand it did not improve 0.06% | `../radar/research_notes/junco-pareto/jepa.md` |

### Heavier prediction when decoding

| Idea | Number | Reason | Where |
|---|---|---|---|
| A filter that adjusts at every sample (NLMS) | From 0.146 to 0.279%, choosing with the result in view | The short version misses the required saving (0.25%) and takes 7.4 ns against a cutoff of 6; the long ones are slower | `27_nlms` |
| Decoding in 16-bit lanes, variant A | Decode 0.892 and encode 0.890 | Same size. Without SIMD it decoded at 1.115 to 1.250 times Junco 1 | `26_carriles` |
| Lanes, variant B | 0.234% smaller, decode 0.974 | The same without SIMD; it also needs another format | `26_carriles` |
| Order per row of lanes (D) | Decode 0.869 (fast) and 0.946 (small) | The small one fails without SIMD; both need another format | `26_carriles`, `30_universal` |
| Version E: lanes, better prediction and more search | 0.961% smaller, decode 0.976 | It encoded at 1.100 of FLAC -8 and the cutoff was 1.00. Without SIMD it decoded at 1.225 | `26_carriles` |
| Bands of 64 coefficients | 0.264% over strong | They almost double decoding time; without SIMD, much worse | `36_mas_ahorro` |
| Recursive bands and a per-group interpolator | 0.03% and about 2% larger | Not worth it | `36_mas_ahorro` |

### Better coding of errors and decisions

| Idea | Number | Reason | Where |
|---|---|---|---|
| Error scale borrowed from the past, without transmitting it | 0.401% **larger** and 2.0 ns more to decode | Junco's variable runs already capture that saving | `../radar/research_notes/junco-pareto/traduccion.md` |
| Choosing left and right instead of mid, per group | 0.023% | Each group has to be encoded twice | `33_escritor` |
| Two header layouts, chosen per group | 0.108% on its own | Each group has to be encoded twice | `33_escritor` |

### Fractals

| Idea | Number | Reason | Where |
|---|---|---|---|
| Copying one octave from another | 0.081% against 0.078% for the random control | It is chance | `32_fractal` |
| Tree instead of the self-adjusting stage | 0.210% larger, decode 0.926 | Two tracks lose a lot | `32_fractal` |
| Layered file that can be trimmed | 0.216% larger | It fails on size, and trimmed it sounds worse than hybrid WavPack | `32_fractal` |

### Other searches

| Idea | Number | Reason | Where |
|---|---|---|---|
| A file that barely changes when the music is edited | Trimming the start resends 0.13 to 0.19% instead of everything | Niche, and cutting the WAV into chunks and compressing them with FLAC did better on 13 of 13 tracks | `29_descubrimiento` |
| Predicting backwards in time | 0.034% at 16 bits and 0.017% at 24 | The effect exists, but is very small | `29_descubrimiento` |
| Deleting barely audible bits | Worse than removing them from the waveform | It also stops being lossless | `29_descubrimiento` |
| Reproducing the noise Audacity adds on export | Found in five of five recordings searched for on purpose; unconfirmed | Niche: closed without further work | `29_descubrimiento` |
| Surveying Chinese technical work | Nothing that changes the frontier | It uses parts Junco already has | `../radar/research_notes/junco-pareto/china-tecnica.md` |

### Can another 1% be saved over strong?

Not with this format (`36_mas_ahorro`, 40 development tracks). Choosing the best of everything tried in each group, with the result in view:

| Extra decoding time accepted | Ceiling on savings over strong |
|---:|---:|
| 0.5% | 0.20% |
| 15% | 0.48% |
| 100% | 0.86% |
| no cap (it came to 120%) | 0.87% |

The best real profile that met the requirements gave 0.242%, with 16% more decoding and 48% more encoding. A "maximum" profile that searched for passages without a cap was also considered: 0.147% smaller than strong and 1.30 times its encoding time. It was not added because it would have gone past FLAC -8.

Arco 1 saved 0.79% over strong on those 40 tracks and 1.58% on the test. The difference is in the tracks: the ceiling in this table does not hold for every collection.

## The test and the final choice

1. On 23 December 2026, normal and strong were frozen and measured once on 36 new tracks. **Normal passed all eight requirements; strong failed the decoding one** by 0.0046 (`28_confirmacion/examen`). The eighth, decoding without SIMD, was later withdrawn because of the build error.
2. For a few hours strong was preferred, on the view that savings are worth more than speed.
3. When the final program was measured, the difference turned out to be 0.2% in development and 0.4% on the test, in exchange for almost twice the time. **Normal** was chosen as the default.

## Second stage: beating FLAC at everything

Compact took less space than FLAC on every track tested, but lost on other things: opening needed 12 KB against 6.5, jumping 262 against 24, and encoding up to 28 MiB of memory against 2. Lautaro Barceló set a new goal: a format well suited to streaming that beats FLAC on every technical measure and on every track, spending part of the size advantage.

### The path

| Idea | Result | Decision | Folder |
|---|---|---|---|
| Groups of 1.5 s instead of 5.9 | 0.16% larger; starting needs 155 KB instead of 614 | Not enough: a jump could drag in 102 MB of quotes | `39_streaming` |
| Reordering the octaves to start playing sooner | 70 KB to start instead of 587, with no growth | Superseded by the next one | `40_matematica` |
| Ordering each run by when it is needed | 9.2 KB to start, 0.02% smaller, decoding 5.5% slower | It works, but does not fix jumps | `42_alternativas_arranque` |
| Charging quotes for what they force to download | Average jump of 277 KB, 0.33% larger | Failed with several threads; fixed later | `41_alternativas_saltos` |
| Both together | 0.576% larger on 45 held-out tracks; the limit was 0.50 | **Did not pass confirmation** | `43_combinacion` |
| Removing the quotes | 2.43% larger than compact, still 4.60% smaller than FLAC -8 | Yes: without quotes nothing is dragged in | `47_citas_sin_arrastre` |
| Entry points every 2,048 pairs, with octaves | Wins the jumps on all 67, but opens with more bytes than FLAC | Superseded | `46_puntos_de_entrada`, `52_mejores_entradas` |
| **Units of 2,048 pairs that decode on their own** | 1.92% smaller than FLAC -8, and wins on opening, jumping and decoding | **Adopted** | `45_unidades_chicas` |
| New decoder, with integer tables | Fewer instructions, cycles and memory than `flac -d` on all 67 | Adopted | `53_pc_y_memoria` |
| Cheap encoder with five profiles | Some profile beats each FLAC level, from `-0` to `-8`, on all 67 | Adopted | `57_escritor_unidades` |
| Single confirmation, 45 tracks | Wins on size, instructions and memory on all 45 | **Passed** | `60_verificacion` |

### What was ruled out in this stage

| Idea | Number | Reason | Folder |
|---|---|---|---|
| Limiting how many quotes can be chained | 1.35 to 1.70% larger | Charging turned out cheaper than forbidding | `40_matematica` |
| Units of 512 and 1,024 pairs | With 512, 55 tracks end up larger than FLAC; with 1,024, 12 | With 2,048, none | `51_margen` |
| Cells with octaves instead of units | 3.57% smaller than FLAC, but without SIMD they decode with 1.73 times its instructions | They lose on decoding | `52_mejores_entradas`, `55_piezas_en_celdas` |
| A filter that learns sample by sample, in units | Ceiling of 0.21 points with 4,096 pairs | The cutoff was 0.3 | `51_margen` |
| Error scale without transmitting it, in cells | 0.09% larger | It does not save | `55_piezas_en_celdas` |
| A fallback that copies FLAC's frames | It never beat FLAC on 1,274 files | It also requires running a FLAC-like encoder | `50_donde_pierde` |

### What stayed as a draft

A container with an index, an audio fingerprint, damage repair and live streaming (`59_contenedor_unidades`). On the 67 development tracks it weighs less than the loose units. It is not in this repository.

## What is still open

- Measuring on a real PC, and comparing the speed of HALAC and the official TAK.
- Measuring the unit format against compressors other than FLAC.
- Adding the container with an index.
- Mono and multichannel.
- A better predictor. The network in `24_g20` showed that there is something left to find, and that it is not cheap.

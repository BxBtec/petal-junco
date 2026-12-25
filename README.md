# Junco, the PETAL audio codec

Junco is a **lossless** audio format: it stores music in a smaller file and gives back exactly the same samples, like FLAC. It is the current version of PETAL, and its files use the `.petal` extension. This repository contains the command-line program, a C library and a macOS player.

**Created and directed by [Lautaro Barceló](https://github.com/lauutt).** [Who did what](#credits).

## Two versions

| | Junco Units | Junco Compact |
|---|---|---|
| **In one line** | The rose without its petals: only the optimizations | The original idea: one petal predicts the next |
| **Uses musical repetition** | No | **Yes** |
| **Best for** | Everyday listening, seeking, streaming | Archiving in the least space |
| **Size against FLAC -8**, 67 development tracks | 1.88% smaller | **6.86% smaller** |
| **Data to jump to a point** | **17 KB** | about 262 KB |
| **How to choose it** | Default, profile `normal` | Profile `compacto` |

Both are lossless, share the `.petal` extension and open with the same program. The [full comparison](#two-formats-one-program) is below.

## Petals of the same rose

No two petals of a rose are identical, but once you have seen one you can guess most of the next.

Music works that way too. A chorus comes back two or three times. A verse returns with other words over the same harmony. A drum loop repeats for minutes. Each return is a little different, and yet it is recognizably the same thing. FLAC does not use any of this: it predicts each sample from at most the 32 before it, so by the time the chorus returns, it has long forgotten the first one.

On 22 December 2026, Lautaro Barceló turned that image into a research question: if the chorus repeats, why store it twice? Find an "ideal petal", predict each new appearance from it, and store only what changed. The project took its name from there, and musical structure became the backbone of the search for compression methods.

What the measurements said:

- **The idea works where the waveform really repeats.** In the [four most repetitive tracks](docs/MEASUREMENTS.md#against-flac--8) of the final test, the compact format is 27 to 59% smaller than FLAC -8. Recalling earlier passages is one of its building blocks.
- **Sounding alike is not enough.** Two performances of the same chorus share notes, not samples. In most music, the savings come from better prediction and cheaper coding of the errors.
- **Looking for petals led to the rest.** The search went through harmonics, octaves, neural networks, fractals and mathematics from other fields. What survived is in this codec; what did not is in the [research log](docs/RESEARCH.md), with the number that ruled it out.

## Then, we pulled off the petals

One idea, the petals, had led to much smaller files. But it made them a poor fit for streaming. A passage could quote an earlier one, which quoted another: in the worst track, jumping to a point could mean downloading 102 MB.

So the goal changed: beat FLAC at everything, not just size. And, like someone plucking a rose, we took the petals off one by one, until only what had grown around them was left: the better predictions, the cheaper way of writing the errors, all the optimizations found along the way. Even without its petals, it still made smaller files than FLAC.

The format was rebuilt around **units of 2,048 sample pairs, about 46 ms, that can each be decoded on their own**. This is **Junco Units**, today's default.

| Average bytes to download, 67 tracks | Junco | FLAC -8 | Tracks where Junco needs less |
|---|---:|---:|---:|
| Start playing | **6,166** | 6,570 | 67 of 67 |
| Jump to a point | **17,420** | 23,760 | 67 of 67 |
| Worst jump in each track | **22,409** | 30,184 | 67 of 67 |

These are byte counts, not network tests, and both formats are assumed to know where the target point is. The file has no seek index yet: the reader builds one when it opens the file. That is instant on disk, but streaming over a network still needs the index to be added.

There was a price: without petals, the default format gives up part of the size advantage.

**The rose is still there, though.** **Junco Compact** is the version that carries the original idea: one petal resembles another, so when a passage comes back, it is predicted from an earlier one and only the difference is stored. Seeking costs more, but the files are smaller: 6.86% below FLAC -8 on the 67 development tracks, against 1.88% for the default, and far more in loop-based music. It is the one to choose for archiving.

## Results: Junco Units

Junco Units, with its `normal` profile, against FLAC at its highest standard level (`-8`). 1 is a tie; lower is better for Junco.

| Junco / FLAC -8 | Average | Worst track | Tracks lost |
|---|---:|---:|---:|
| Size | **0.979** | 0.999 | 0 of 45 |
| Instructions to encode | **0.435** | 0.515 | 0 of 45 |
| Memory to encode | **0.828** | 0.846 | 0 of 45 |
| Instructions to decode | **0.675** | 0.790 | 0 of 45 |
| Memory to decode | **0.810** | 0.820 | 0 of 45 |

These 45 tracks were not used to design this version. They were measured once, with the pass rule written beforehand. One thread, Apple M5 Max, FLAC 1.5.0 without its MD5 fingerprint, which would give it more work. All 45 came back exact.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/graficos/confirmacion-oscuro.svg">
  <img src="docs/graficos/confirmacion-claro.svg" alt="The 45 tracks on the five measures: every point falls on Junco's side.">
</picture>

## State of the art: what can be claimed

**Among everything we measured, this project's compressors set the state of the art in size against speed.** Two separate comparisons support that, one per format:

1. **Junco Units beats all nine FLAC levels.** For each level from `-0` to `-8`, some Junco profile produces a smaller file with less work, on every one of 67 tracks.
2. **Junco Compact is on the frontier of 33 compressors**, including OptimFROG, Monkey's Audio, WavPack, TAK and MPEG-4 ALS. None of the 29 outside ones is both smaller and faster.

That is the full scope of the claim. The speed of HALAC and of the official TAK has not been measured, neither has speed on a real PC, and the unit format has only been compared with FLAC. This is not a statement about every compressor in existence.

### Frontier 1: Junco Units against FLAC

Better compression usually costs more work, so the two have to be read together. A compressor is on the **Pareto frontier** when no other beats it on one without losing on the other.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/graficos/frontera-unidades-oscuro.svg">
  <img src="docs/graficos/frontera-unidades-claro.svg" alt="Size against instructions to encode. Junco's five profiles sit below and to the left of FLAC's nine levels.">
</picture>

| | Size against FLAC -8 | Instructions per pair | Cycles per pair |
|---|---:|---:|---:|
| Junco `minimo` | +2.60% | 100 | 30 |
| Junco `rapido` | +0.17% | 114 | 34 |
| Junco `medio` | −1.25% | 159 | 45 |
| **Junco `normal`** | **−1.88%** | **329** | **85** |
| Junco `fuerte` | −2.03% | 500 | 130 |
| FLAC -0 | +10.22% | 168 | 57 |
| FLAC -5 | +1.05% | 283 | 82 |
| FLAC -8 | 0 | 786 | 209 |

A pair is one left and one right sample. These are the 67 development tracks, the same ones Junco was tuned on. The advantage holds without SIMD, the instructions that process several numbers at once.

### Frontier 2: the 33 compressors

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/graficos/frontera-comprimir-oscuro.svg">
  <img src="docs/graficos/frontera-comprimir-claro.svg" alt="Size against encoding time, 33 compressors. Junco 1, Junco Compact, Compact Strong and Arco 1 form the lower-left edge.">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/graficos/frontera-leer-oscuro.svg">
  <img src="docs/graficos/frontera-leer-claro.svg" alt="Size against decoding time, 33 compressors. The three Juncos tie on time; Arco 1 is smaller and slower.">
</picture>

| | Size, % of WAV | Encode 1 hour | Decode 1 hour |
|---|---:|---:|---:|
| **Junco Compact** | **52.40%** | **3.0 s** | **1.2 s** |
| Junco Compact Strong | 52.21% | 5.4 s | 1.2 s |
| Arco 1, laboratory codec | 51.53% | 25.1 s | 2.5 s |
| OptimFROG 10 | 52.78% | 227.1 s | 136.1 s |
| FLAC -8 | 55.70% | 7.0 s | 2.8 s |
| FLAC -5 | 56.23% | 3.2 s | 2.8 s |
| TTA | 59.14% | 2.9 s | 2.1 s |

These are 32 of the 36 tracks in the test: four very repetitive ones that favor Junco are left out. The frontier is the same with all 36. This FLAC does compute MD5; without it, Junco Compact takes 0.48 of FLAC -8's time to encode and 0.66 to decode.

**The two frontiers cannot be combined:** they use different tracks and a different measure of cost. The full table is in [docs/MEASUREMENTS.md](docs/MEASUREMENTS.md).

## Two formats, one program

| | Junco Units | Junco Compact |
|---|---|---|
| Profiles | `minimo`, `rapido`, `medio`, **`normal`**, `fuerte` | `compacto`, `compacto-fuerte` |
| Size against FLAC -8, 67 tracks | 1.88% smaller (normal) | **6.86% smaller** (compacto) |
| Data needed to jump to a point | **17 KB** (FLAC: 24) | about 262 KB |
| Memory to encode | about 2 MiB | up to 28 MiB |
| A damaged byte affects | 2,048 pairs, 0.05 s | a 6 s group and those that quote it |
| Best for | general use, seeking, streaming | archiving in the least space |

Profile names are in Spanish, as typed on the command line: *minimum*, *fast*, *medium*, *normal*, *strong*, *compact* and *compact-strong*.

**Normal** is the default because it beats FLAC on everything in the results table. In exchange, it takes 5.35% more space than compact overall. Half the tracks lose less than 1.8%; loop-based ones lose up to 75%, because compact can quote an earlier passage and units cannot.

The program, the library and the player recognize both formats on their own.

## How it got here

1. **Junco 1.** Nineteen generations of experiments. The first ones bet on oscillators and neural networks, and almost all the savings came from elsewhere: predicting each sample from the previous ones, finding repeated passages, and writing the errors with a very fast coder.
2. **Junco Compact.** The same format, with an encoder that makes better decisions. On new tracks it met seven requirements and joined the frontier of the 33. The eighth, fast decoding without SIMD, was withdrawn because it had been measured incorrectly.
3. **Junco Units.** Compact lost to FLAC on opening, seeking and memory. Everything was redesigned around independent units, spending part of the size advantage to win on the rest.

## Usage

### Command line

You need a C++20 compiler and `make`. There are no other dependencies. Commands and messages are in Spanish.

```sh
make                                              # builds construido/junco

construido/junco song.wav song.petal              # encode with the normal profile
construido/junco compacto song.wav song.petal     # smaller; seeking costs more
construido/junco leer song.petal back.wav         # decode ("leer" = read)
construido/junco info song.petal                  # format, size and tags
construido/junco comprobar song.petal             # read everything and check integrity

construido/junco etiquetar song.petal TITLE="Title" ARTIST="Artist" COVER=@cover.jpg
construido/junco etiquetar song.petal             # remove the tags
```

The destination file must not exist. Encoding and decoding accept a thread count from 1 to 32 as the last argument. It only speeds up the compact profiles, and the file is the same with any count.

### Player

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/reproductor-oscuro.png">
  <img src="docs/reproductor-claro.png" width="760" alt="The Junco player: on the left, a record with the cover art at its center and a tonearm; on the right, the title, the frequency bands and the controls; below, the playlist.">
</picture>

A native app for macOS 14 or later, with its interface in Spanish. Drag in files or folders and it starts playing.

```sh
make abrir      # build and open it
make instalar   # install it
```

- **The record does not spin.** The groove is drawn from the track's real volume, and the arm shows where you are. Click the groove to jump there; click the center to play or pause.
- **Four displays:** third-octave bands, spectrum curve with its average, a map of the whole track (also clickable) and stereo. Each channel's level is always visible.
- **Playlist** with search, shuffle, repeat and M3U. Playback is gapless between tracks that share a sample rate. It plays both `.petal` formats, plus FLAC, WAV, AIFF, ALAC, AAC and MP3.
- **Batch converter** from WAV, FLAC, AIFF and ALAC to `.petal`, using the normal, strong or compact profile. It keeps tags and cover art, compares the result with the original sample by sample, and never deletes or overwrites files.
- **Light or dark** appearance, following the system.

| Key | Action |
|---|---|
| Z X C V B | Previous, play, pause, stop, next (as in Winamp) |
| S, R | Shuffle, repeat |
| J, L | Search the playlist, add files |
| 1 to 4 | Switch display |

The app is signed on your machine and is not notarized by Apple. If you copy it to another Mac, the system will ask for permission to open it.

### C library

`make` also builds `construido/libjunco.a`. The full interface is in [codec/junco.h](codec/junco.h).

```c
#include <stdio.h>
#include "junco.h"

int main(void) {
    char error[JUNCO_ERROR];
    if (!junco_comprimir("song.wav", "song.petal", "normal", 1, error)) {
        fprintf(stderr, "%s\n", error);
        return 1;
    }
    return 0;
}
```

```sh
cc -Icodec -c example.c && c++ example.o construido/libjunco.a -pthread -o example
```

You can also open a `.petal` in either format, jump to any point and read it in parts without decoding the whole file. A single reader must not be used from two threads at once.

## What is in the repository

Folder and source names are in Spanish.

| Folder | Contents |
|---|---|
| [codec/](codec) | Command-line program and library. `unidades/` is the unit format and `nucleo/` the compact one |
| [app/](app) | macOS player and converter |
| [docs/](docs) | Explanation, specifications, measurements, research and charts |
| [datos/](datos) | Data: results as CSV, track by track |
| [herramientas/](herramientas) | Tools: `graficos.py` rebuilds the charts and tables; `lector_referencia.py` reads both formats in Python, without using the codec |
| [pruebas/](pruebas) | Tests for the codec, damaged files and reference fingerprints |

`make graficos` rebuilds the charts from `datos/` with Python 3, with nothing to install.

## Tests

```sh
make probar          # round trips, library, program and damaged files; two minutes
make probar-formato  # the Python reader against the C++ one, on synthetic signals
make probar-app      # the player, silently (opens the window)
make probar-rutas    # the non-SIMD build and each x86 level; about six minutes
make fuzz            # random damage for SEGUNDOS=900 seconds
```

On the development Mac, all of them passed for this version except `fuzz`, which was run on the previous one: 348,566 deliberately damaged files, and none broke the readers.

On GitHub's machines, with the [GCC 15 fix](https://github.com/BxBtec/petal-junco/pull/1):

- **Linux x86-64, g++ and clang:** everything passed, including the non-SIMD, SSE2, SSE4.1 and AVX2 builds.
- **macOS arm64:** the native tests and the Python reader passed. The x86-64 build under Rosetta fails now and then when reading samples as floating-point numbers. The cause is unknown and the [issue is open](https://github.com/BxBtec/petal-junco/issues/2).

**If you made 24-bit compact files with a GCC 15 build from before that fix,** encode them again from the original WAV. The program that wrote them could read them back, but the independent reader rejected them. Junco Units files are not affected.

## Limits

- **Stereo only**, 16 or 24 bits, 8 to 384 kHz. No mono or multichannel.
- **Speed has not been measured on a real PC.** Under Rosetta translation, Junco Units loses to FLAC `-0`, `-1` and `-2` on some tracks. Windows is untested.
- **The figures in the results table come from the laboratory program.** The one in this repository wrote the same bytes on the six tracks compared, with 0 to 3% more instructions. The memory advantage shrinks: 2.1 to 2.3 MiB to encode against FLAC's 2.3 to 2.4, and **nearly a tie to decode** (1.95 to 2.00 against 2.00 to 2.03).
- **Compact has no valid non-SIMD measurement.** The earlier ones favored Junco because of a build error and [were withdrawn](docs/MEASUREMENTS.md#with-and-without-simd).
- **FLAC is smaller in some cases:** silence, constant values, pure noise, some 24-bit tones and very short clips.
- **The 45 confirmation tracks** were not used to choose this version, but they had already been used to test another Junco variant.
- **It is a young format,** and few programs open it. Keep your originals.
- The music measured comes from freely licensed or personal collections. Other music may give different savings.

## Further reading

- [How it works](docs/HOW-IT-WORKS.md): both algorithms, with no prior knowledge assumed.
- [Measurements](docs/MEASUREMENTS.md): protocols, the 33 compressors, the nine FLAC levels, memory and uncertainty.
- [Research](docs/RESEARCH.md): the ideas adopted and the ones ruled out.
- Specifications: [units](docs/FORMAT-UNITS.md) and [compact](docs/FORMAT-COMPACT.md).

## Credits

**[Lautaro Barceló](https://github.com/lauutt)** conceived PETAL and directed the research from the first hypothesis to this release:

- **The founding idea and the name:** the petals, and musical repetition as the basis for compression.
- **The goals:** compete on the Pareto frontier rather than on size alone, keep the decoder light, make the format suit streaming, and beat FLAC on every technical measure.
- **The lines of research,** including looking outside audio for ideas. Three that Lautaro asked to explore led to parts of the compact encoder: [fractals, JEPA and Chinese mathematics](docs/RESEARCH.md#where-each-one-came-from).
- **The decisions:** what to pursue, what to drop as too niche, how to trade size against speed, and which profile became the default.

AI agents working under that direction wrote the code, ran the experiments and drafted the documentation.

If you use or discuss this work, please credit Lautaro Barceló and link to this repository. GitHub's "Cite this repository" button has the reference.

## License

[MIT](LICENSE), copyright BxBtec. The repository includes zlib 1.2.12, under its own license, in [codec/zlib/](codec/zlib). The test tracks are not redistributed: [datos/manifiesto.csv](datos/manifiesto.csv) lists where to download them and under which license.

# How Junco works

This document explains both formats without assuming prior knowledge. The exact byte layout is in [FORMAT-UNITS.md](FORMAT-UNITS.md) and [FORMAT-COMPACT.md](FORMAT-COMPACT.md).

## The idea in one paragraph

Digital audio is a list of numbers: 44,100 per second and per channel on a CD. Each number is a **sample**, and a left sample with its right one form a **pair**. Music changes gradually, so each sample can be guessed fairly well from the previous ones. Junco stores the instructions for guessing, and then the errors. Because the errors are much smaller numbers than the samples, they take less space. The decoder makes the same guess, adds the stored error and gets the original sample, exactly.

Those errors are almost the whole file: 99.6% in Junco 1. Shrinking them is the job.

## Junco Units

This is the default format, used by the profiles `minimo` to `fuerte`. The code is in `codec/unidades/`.

```
WAV → units of 2,048 pairs → two channels → prediction → cross-channel filter → rANS → .petal
```

**Units that decode on their own.** The track is cut every 2,048 pairs, about 46 milliseconds. Each unit carries everything it needs: to jump to a point, it is enough to read the unit that contains it. The price is that each one has to explain again how to predict, and cannot quote an earlier passage.

**Two channels.** Whichever combination takes less space is stored: left and right, mid and difference, or one channel and the difference.

**Prediction.** Each sample is estimated as a sum of the previous ones multiplied by coefficients; the format allows up to 48. A unit can be split in halves, down to sections of 512, if each part is better served by a different predictor. Each coefficient is stored as one of 85 possible values, with tables that already know which are frequent, so describing the predictor is cheap.

**A start without history.** The first sample has nothing to be predicted from, the second has only one before it, and so on. Instead of storing them whole, a predictor that grows one coefficient at a time is used.

**Cross-channel filter.** A short filter of up to 17 coefficients removes from one channel's error whatever resembles the other's.

**Writing the errors.** This uses rANS, which spends few bits on the frequent and many on the rare. Four states advance at once to make good use of the processor. At the end, the spare room in those states holds the rest of the unit's data, which is why the header takes so little.

**Why encoding is cheap.** The encoder computes the signal's statistics once, with integers, and decides everything from them instead of trying each option. Profiles differ in how many options they compare. There is also a cap on the decoder's work: about 24 coefficients per sample.

**Memory.** It works on one unit at a time, so usage does not depend on the length of the track.

The rest of this document explains the compact format. Several parts are the same.

## Junco Compact

This is the format of the `compacto` and `compacto-fuerte` profiles. The file in `codec/nucleo/` that holds each part is given in parentheses.

```
WAV → groups → amplitude scales → repeated passages → mid and difference
    → six octaves → prediction → the other channel → fine adjustment → rANS → .petal
```

The decoder follows the path in reverse.

## 1. Groups

The track is cut into groups of 262,144 pairs, about 5.9 seconds at 44.1 kHz (`onda/grupos.hpp`). Each group carries its size and a **CRC**, a check number that reveals whether the file was damaged. There is another CRC for the whole audio.

Groups serve three purposes: jumping to a point in the track without reading what comes before, encoding several at once, and using little memory. They are always written in order, so the file is identical with one thread or thirty-two. If a group gains nothing from compression, it is stored as is.

## 2. Amplitude scales

Some recordings went through a volume change or a conversion that left impossible values: for example, only one in three numbers appears. Junco detects this, stores which values exist and compresses the position of each one in that list, which is a smaller number (`onda/ganancia.hpp`, `onda/alfabeto.hpp`, `onda/mapa18.hpp`). Exceptions are stored separately. In most tracks there is nothing to exploit, and this step does nothing.

## 3. Memory of repeated passages

This is the petal idea at work. A drum loop or a sample comes back many times. Junco finds them like this (`ruta/votos.hpp`, `faro/`, `memoria/motivos.hpp`):

1. Every 512 samples, it takes a signature from the peaks of the waveform.
2. When two signatures match, they vote for the distance between them. With four votes, that distance becomes a candidate.
3. It subtracts the earlier passage, multiplied by a weight to compensate for volume changes.
4. If the group gets smaller, it keeps the subtraction. If not, it discards it.

The minimum distance is a quarter of a second and the maximum about 16.8 million pairs: more than six minutes at 44.1 kHz. This explains the savings of 27 to 59% on the four repetitive tracks of the [test](MEASUREMENTS.md). Without looking at the past, the files of the 67 development tracks would grow by 2.33%.

## 4. Mid and difference

The two channels usually resemble each other. Instead of left and right, their average and their difference are stored. Rounding the average might seem to lose information, but the difference tells whether there was rounding, so the step can be undone without error.

## 5. Six octaves

The signal is split into frequency bands: the upper half, then the upper half of what is left, and so on for six levels (`onda/arbol.hpp`, `ruta/silbo.hpp`). Each band behaves more evenly than the mix and is easier to predict.

Ordinary filters work with decimals and lose precision. Here **lifting** is used: one half of the samples is modified using the other, with integer arithmetic. Because the other half did not change, the decoder can repeat the same calculation and undo it exactly.

## 6. Linear prediction

In each block of up to 4,096 samples, the next sample is estimated as a sum of the previous ones, each multiplied by a coefficient (`onda/lpc.hpp`). The number of samples considered is the predictor's **order**. A high order guesses better, but there are more coefficients to store and the decoder does more multiplications. Junco uses up to order 48.

Only the encoder makes the four decisions that follow. The decoder receives them already made, so improving them did not slow it down.

### Tree of halves

A block can have a drum hit in the middle, and a single predictor serves both sides badly. Junco tries splitting 4,096 samples into two sections of 2,048, those into two of 1,024 and those into two of 512 (`onda/diadico.hpp`). Then it walks the tree from the bottom up and keeps each split only if it saves more than it costs to write down.

It is cheap because a block's statistics are the sum of those of its halves: they are computed once, at the bottom, and added upwards. The idea came from an investigation into fractals. Splitting blocks recursively already existed in MPEG-4 ALS.

### Both channels, chosen together

The decoder processes both channels together and, in each section, works with the higher of the two orders. If one channel asks for order 8 and the other for 32, it pays 32 for both. Junco 1 chose each channel separately and did not see that cost.

Now they are chosen together (`onda/conjunto.hpp`). For each section, the bits saved by a higher order are weighed against a price for the time it adds to the decoder. This was the part that contributed the most: on its own it saves 0.393%, which already includes the tree.

### Even level

Before the coefficients are computed, the signal is leveled every 128 samples, so that a loud part does not dominate a quiet one. The strong profile repeats the fit using the error from the first pass instead of the signal.

### Optimal cuts

Errors are written in runs, and each run declares how large they are. Short runs give a more precise description; long runs mean fewer descriptions to store. Junco evaluates every way of dividing units of 32 samples into runs of 32 to 1,024 and keeps the cheapest (`onda/cortes.hpp`). It uses **dynamic programming**, a method that finds the best combination without trying them one by one.

## 7. What is still shared

After prediction, one channel's error can still resemble the other's. A short filter of up to 25 coefficients uses one to estimate the other (`onda/cruce.hpp`).

Finally, a small stage looks at the last few samples and corrects itself as it goes. The decoder does the same, so its coefficients do not have to be stored. Because it costs decoding time, it is switched on group by group, only where it saves enough (`ruta/silbo/causal.hpp`).

## 8. Writing the errors: rANS

Small errors are frequent and large ones rare. An **entropy coder** takes advantage of that: it spends few bits on the frequent and many on the rare. Junco uses **rANS** (`onda/ans.hpp`), which compresses almost as well as theory allows and decodes with few operations.

- The frequency tables come with the program, not with each file.
- Four interleaved states advance so that the processor can work in parallel.
- The lowest bits of each error are almost random. They are stored uncompressed: in Junco 1 they were 74% of the file.

## Why the file comes out the same on every machine

Two processors can round the same decimal calculation differently. That never affected the audio, because the decoder works with integers. But the encoder could choose a slightly different predictor and write another file, equally correct. It was solved like this:

- The signal's statistics are computed with integers (`onda/entera.hpp`).
- Logarithms, sines and exponentials are the project's own, and sums follow a fixed order (`onda/fijo.hpp`).
- The compiler is forbidden from fusing multiplications with additions (`-ffp-contract=off`).
- zlib, which compresses the description of the repeated passages, is included at a fixed version.

The three variants (NEON for ARM, SSE2 for x86 and one without special instructions) wrote the same file on the 67 development tracks. The last one was compiled on the Mac with some NEON still in it; without it, it was tested on synthetic signals and under Rosetta. The cost was 14% more encoding time on the Mac.

**There was one exception, now fixed.** On Linux x86-64, GCC 15 changed the result of an integer calculation in the octave filter, and its builds wrote different 24-bit compact files. The same program read them back exactly, but the independent reader rejected them. [The fix](https://github.com/BxBtec/petal-junco/pull/1) turns off one automatic optimization in that function. Since then, g++ and clang builds match the reference fingerprints at every instruction level.

## Why it uses little memory

The first version loaded the whole track, in case a passage repeated: up to 811 MiB. But the track is already on disk. Now the encoder makes two passes (`onda/corta.hpp`, `onda/cita.hpp`):

1. In the first, it collects the repetition votes, which take little space.
2. In the second, it encodes group by group and rereads from the WAV only the passages it needs. A cache of about 3 MiB avoids rereading the most used ones.

At the end it checks that both passes read the same data, in case someone modified the file in between. The peak dropped to 26 MiB in compact and 47 in compact-strong, in exchange for 5 to 10% more time in compact.

The decoder keeps only the sectors of 2,048 pairs that another group will need.

## Compact and compact-strong

| | Compact | Compact-strong |
|---|---|---|
| Tree, joint choice and optimal cuts | yes | yes |
| Predictor fitting passes | 1 | 2 |
| Passage search | Junco 1's | more candidates, with a cap on the work |
| Tracks longer than about 14 minutes at 44.1 kHz | the same | without the extra search |

The cap on work is counted in operations, never with a clock. If it depended on time, the file would change with how busy the machine is.

## Tags

The title, artist and cover art go in an optional tail after the audio, of up to 16 MiB and with its own CRC (`codec/cola.hpp`). A file without tags is identical to the one the laboratory wrote. Readers older than this repository reject files that have a tail. It works the same way in both formats.

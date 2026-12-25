/* Junco: lossless audio. C interface to read, encode and tag .petal files.
 * Two formats share the extension: units (docs/FORMAT-UNITS.md) and compact (docs/FORMAT-COMPACT.md).
 * Every function accepts both and tells them apart on its own.
 * Functions that can fail return 0 (or NULL) and leave a message, in Spanish, in `error`, of JUNCO_ERROR bytes.
 * One reader cannot be used from two threads at once; two readers of the same file can.
 * Names are in Spanish: abrir = open, cerrar = close, describir = describe, leer = read, verificado = verified,
 * etiqueta = tag, comprimir = encode, descomprimir = decode; lector = reader, pares = pairs, hilos = threads. */
#ifndef JUNCO_H
#define JUNCO_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define JUNCO_ERROR 256
#define JUNCO_UNIDADES 1
#define JUNCO_COMPACTO 2
typedef struct junco_lector junco_lector;
typedef struct {
    uint32_t hz, bits, pares;   /* always two channels; a pair is two samples */
    uint64_t bytes_archivo, bytes_audio; /* bytes_audio does not count the tags */
    uint32_t formato;           /* JUNCO_UNIDADES or JUNCO_COMPACTO */
} junco_datos;

junco_lector *junco_abrir(const char *ruta, char *error);
void junco_cerrar(junco_lector *);
junco_datos junco_describir(const junco_lector *);
/* Interleaved integer PCM, little endian, 2 or 3 bytes per sample. */
int junco_leer(junco_lector *, uint32_t inicio, uint32_t pares, void *pcm, char *error);
/* The same samples divided by 2^(bits-1), in two separate channels. Exact in float. */
int junco_leer_float(junco_lector *, uint32_t inicio, uint32_t pares, float *izq, float *der, char *error);
/* 1 once the whole track has been read and the checks matched: each unit's, or the PCM CRC in compact. */
int junco_verificado(const junco_lector *);

/* Tags. The key is uppercase ASCII, as in Vorbis: TITLE, ARTIST, ALBUM. The cover art goes in COVER. */
size_t junco_etiquetas(const junco_lector *);
int junco_etiqueta(const junco_lector *, size_t i, const char **clave, size_t *nclave,
                   const uint8_t **valor, size_t *nvalor);
typedef struct {const char *clave; const uint8_t *valor; size_t largo;} junco_campo;
/* Replaces all the tags. With n = 0 it removes them. The audio is not touched. */
int junco_etiquetar(const char *ruta, const junco_campo *campos, size_t n, char *error);

/* Unit profiles: "minimo", "rapido", "medio", "normal" (the default, also with NULL) and "fuerte".
 * Compact profiles, smaller and with costlier seeking: "compacto" and "compacto-fuerte".
 * The input is a 16- or 24-bit stereo PCM WAV. The destination must not exist.
 * hilos, from 1 to 32, only speeds up the compact format; the file is the same with any value. */
int junco_comprimir(const char *wav, const char *petal, const char *perfil, int hilos, char *error);
int junco_descomprimir(const char *petal, const char *wav, int hilos, char *error);
#ifdef __cplusplus
}
#endif
#endif

/* Junco: audio sin pérdida. Interfaz en C para leer, comprimir y etiquetar archivos .petal.
 * Hay dos formatos con la misma extensión: por unidades (docs/UNIDADES.md) y compacto (docs/FORMATO.md).
 * Todas las funciones aceptan los dos y los distinguen solas.
 * Las funciones que pueden fallar devuelven 0 (o NULL) y dejan un mensaje en `error`, de JUNCO_ERROR bytes.
 * Un lector no se puede usar desde dos hilos a la vez; dos lectores del mismo archivo, sí. */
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
    uint32_t hz, bits, pares;   /* siempre dos canales; un par son dos muestras */
    uint64_t bytes_archivo, bytes_audio; /* bytes_audio no cuenta las etiquetas */
    uint32_t formato;           /* JUNCO_UNIDADES o JUNCO_COMPACTO */
} junco_datos;

junco_lector *junco_abrir(const char *ruta, char *error);
void junco_cerrar(junco_lector *);
junco_datos junco_describir(const junco_lector *);
/* PCM intercalado, entero, little endian, de 2 o 3 bytes por muestra. */
int junco_leer(junco_lector *, uint32_t inicio, uint32_t pares, void *pcm, char *error);
/* Las mismas muestras divididas por 2^(bits-1), en dos canales separados. Exacto en float. */
int junco_leer_float(junco_lector *, uint32_t inicio, uint32_t pares, float *izq, float *der, char *error);
/* 1 cuando ya se leyó toda la obra y coincidieron los controles: el de cada unidad, o el CRC del PCM en el compacto. */
int junco_verificado(const junco_lector *);

/* Etiquetas. La clave es ASCII en mayúsculas, como en Vorbis: TITLE, ARTIST, ALBUM. La tapa va en COVER. */
size_t junco_etiquetas(const junco_lector *);
int junco_etiqueta(const junco_lector *, size_t i, const char **clave, size_t *nclave,
                   const uint8_t **valor, size_t *nvalor);
typedef struct {const char *clave; const uint8_t *valor; size_t largo;} junco_campo;
/* Reemplaza todas las etiquetas. Con n = 0 las quita. El audio no se toca. */
int junco_etiquetar(const char *ruta, const junco_campo *campos, size_t n, char *error);

/* Perfiles por unidades: "minimo", "rapido", "medio", "normal" (el predeterminado, también con NULL) y "fuerte".
 * Perfiles compactos, más chicos y con saltos más caros: "compacto" y "compacto-fuerte".
 * La entrada es un WAV PCM estéreo de 16 o 24 bits. El destino no puede existir.
 * hilos, de 1 a 32, sólo acelera el formato compacto; el archivo es el mismo con cualquiera. */
int junco_comprimir(const char *wav, const char *petal, const char *perfil, int hilos, char *error);
int junco_descomprimir(const char *petal, const char *wav, int hilos, char *error);
#ifdef __cplusplus
}
#endif
#endif

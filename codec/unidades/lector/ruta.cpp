// Se compila una vez por juego de instrucciones. El Makefile da RUTA en x86: sse2, sse41 y avx2.
#include "comun.hpp"
#ifndef RUTA
#if NEON
#define RUTA neon
#else
#define RUTA escalar
#endif
#endif
#include "lector.hpp"
extern const Ruta PEGAR(ruta_,RUTA)={TEXTO(RUTA),RUTA::mesa,RUTA::leer};

// W29. Coeficientes FIR Q12 conocidos por ambos extremos.
// El decodificador hace una lectura contigua de los 64 enteros.
#pragma once
#include <cstdint>
namespace petal::espectro {
inline constexpr uint32_t palabras=33;
inline constexpr uint32_t marca=253;
inline constexpr uint32_t control=(palabras<<16)|(29<<8)|marca;
void analizar(const int32_t* x,int32_t* e,int n,uint32_t* cabecera,int variante);
void sintetizar(int32_t* x,const int32_t* e,int n,const uint32_t* cabecera,int variante);
}

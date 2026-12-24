// Autocorrelaciones exactas de muestras de 16 bits. Como la suma es entera, cada máquina puede hacerla en el orden que
// más le convenga: el resultado es el mismo. Las normas de las dos ventanas acotan todas las sumas, también las parciales
// (Cauchy-Schwarz). Si las dos quedan por debajo de 2^31, alcanza con 32 bits; si no, se usa el camino de 64.
#pragma once
#include "nivel.hpp"
#include <cstdint>
#include <cstring>
#ifdef __aarch64__
#include <arm_neon.h>
#endif
namespace onda::entera {
using std::int16_t;using std::int64_t;using std::uint64_t;using std::int32_t;
#if defined(__aarch64__)
template<int L>
inline void grupo(const int16_t* z,const int16_t* p,int n,double* r){
    int32x4_t v[L],w[L];
    #pragma clang loop unroll(full)
    for(int k=0;k<L;k++)v[k]=w[k]=vdupq_n_s32(0);
    for(int i=0;i<n;i+=8){
        const auto a=vld1q_s16(z+i);
        #pragma clang loop unroll(full)
        for(int k=0;k<L;k++){const auto b=vld1q_s16(p+i-k);v[k]=vmlal_s16(v[k],vget_low_s16(a),vget_low_s16(b));w[k]=vmlal_high_s16(w[k],a,b);}
    }
    for(int k=0;k<L;k++)r[k]=double(vaddvq_s32(vaddq_s32(v[k],w[k])));
}
constexpr int A=8;
#elif defined(UNIVERSAL_X86) && !defined(PETAL_SIN_SIMD)
template<int L>
inline void grupo(const int16_t* z,const int16_t* p,int n,double* r){
    __m128i v[L];
    UNIVERSAL_DESPLEGAR
    for(int k=0;k<L;k++)v[k]=_mm_setzero_si128();
    for(int i=0;i<n;i+=8){
        const __m128i a=_mm_loadu_si128(reinterpret_cast<const __m128i*>(z+i));
        UNIVERSAL_DESPLEGAR
        for(int k=0;k<L;k++)v[k]=_mm_add_epi32(v[k],_mm_madd_epi16(a,_mm_loadu_si128(reinterpret_cast<const __m128i*>(p+i-k))));
    }
    UNIVERSAL_DESPLEGAR
    for(int k=0;k<L;k++){__m128i s=_mm_add_epi32(v[k],_mm_shuffle_epi32(v[k],0x4e));s=_mm_add_epi32(s,_mm_shuffle_epi32(s,0xb1));r[k]=double(_mm_cvtsi128_si32(s));}
}
constexpr int A=8;
#else
// Dos retardos por multiplicación de 64 bits: a*(x+y*2^32). La mitad baja con signo se descuenta de la alta al final.
// h[i] = z[i] + z[i-1]*2^32 se arma una vez por hoja y sirve para todos los retardos.
template<int L>
UNIVERSAL_FUERA void grupo(const int64_t* z,const uint64_t* h,int n,double* r){
    static_assert(L%2==0);uint64_t s[L/2];
    UNIVERSAL_DESPLEGAR
    for(int k=0;k<L/2;k++)s[k]=0;
    for(int i=0;i<n;i++){
        const uint64_t a=uint64_t(z[i]);
        UNIVERSAL_DESPLEGAR
        for(int k=0;k<L/2;k++)s[k]+=a*h[i-2*k];
    }
    UNIVERSAL_DESPLEGAR
    for(int k=0;k<L/2;k++){const int32_t b=int32_t(uint32_t(s[k]));r[2*k]=double(b);r[2*k+1]=double(int32_t(uint32_t((s[k]-uint64_t(int64_t(b)))>>32)));}
}
#ifndef ENTERA_L
#define ENTERA_L 16
#endif
constexpr int A=ENTERA_L;
#endif
// Calcula los retardos 0 a m; puede escribir hasta A-1 de más, pero lee sólo hasta z[-m-A].
inline void correlar(const int16_t* z,int n,int m,double* r){
    int64_t e=0,f=0;
    for(int i=0;i<n;i++)e+=int32_t(z[i])*z[i];
    f=e;for(int i=1;i<=m+A;i++)f+=int32_t(z[-i])*z[-i]; // cota de cualquier ventana corrida
    double t[K+4+A];
    if(n<=512 && e<(int64_t(1)<<31) && f<(int64_t(1)<<31)){
#if defined(__aarch64__) || defined(UNIVERSAL_X86) && !defined(PETAL_SIN_SIMD)
        int j=0;for(;j+A<=m+1;j+=A)grupo<A>(z,z-j,n,t+j);
        for(;j+2<=m+1;j+=2)grupo<2>(z,z-j,n,t+j);
        if(j<=m)grupo<1>(z,z-j,n,t+j);
#else
        int64_t w[512];uint64_t h[512+K];
        for(int i=0;i<n;i++)w[i]=z[i];
        for(int i=-m-1;i<n;i++)h[K+i]=uint64_t(int64_t(z[i]))+(uint64_t(int64_t(z[i-1]))<<32);
        int j=0;for(;j+A<=m+1;j+=A)grupo<A>(w,h+K-j,n,t+j);
        for(;j<=m;j+=2)grupo<2>(w,h+K-j,n,t+j);
#endif
    }
    else for(int j=0;j<=m;j++){int64_t s=0;for(int i=0;i<n;i++)s+=int32_t(z[i])*z[i-j];t[j]=double(s);}
    for(int j=0;j<=m;j++)r[j]=t[j];
}
}

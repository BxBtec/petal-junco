// Lo que gcc y clang traen de fábrica y MSVC no. Mismos resultados.
#pragma once
#include <cstdint>
#include <cstring>
#if defined(_MSC_VER) && !defined(__clang__)
#define PORTATIL_FUERA __declspec(noinline)
#define PORTATIL_DENTRO __forceinline
#include <intrin.h>
#else
#define PORTATIL_FUERA __attribute__((noinline))
#define PORTATIL_DENTRO inline __attribute__((always_inline))
#endif
#if defined(_M_X64) || defined(__x86_64__)
#define PORTATIL_SSE2 1
#include <emmintrin.h>
#endif
namespace portatil {
// Mitad alta de un producto de 64 por 64 bits.
inline uint64_t alto(uint64_t a,uint64_t b){
#if defined(_MSC_VER) && defined(_M_X64) && !defined(PORTATIL_GENERICO)
    return __umulh(a,b);
#elif defined(__SIZEOF_INT128__) && !defined(PORTATIL_GENERICO)
    return uint64_t((static_cast<unsigned __int128>(a)*b)>>64);
#else
    const uint64_t al=uint32_t(a),ah=a>>32,bl=uint32_t(b),bh=b>>32,m=ah*bl+((al*bl)>>32),n=al*bh+uint32_t(m);
    return ah*bh+(m>>32)+(n>>32);
#endif
}
// Los 64 bits bajos de techo(2^(64+s)/f), con división larga. Sólo se usa al armar las tablas.
inline uint64_t inverso(uint32_t s,uint32_t f){
    const uint64_t alta=uint64_t(1)<<s,baja=f-1;uint64_t resto=0,q=0;
    for(int j=127;j>=0;j--){
        resto=resto*2+((j>=64?alta>>(j-64):baja>>j)&1);q<<=1;
        if(resto>=f){resto-=f;q|=1;}
    }
    return q;
}
#if (defined(__GNUC__) || defined(__clang__)) && !defined(PORTATIL_GENERICO)
using V=uint32_t __attribute__((vector_size(16)));
#else
union V {
    uint32_t v[4];
#ifdef PORTATIL_SSE2
    __m128i m;
    #define PORTATIL_OP(op,f) friend V operator op(V a,V b){a.m=f(a.m,b.m);return a;}
    PORTATIL_OP(&,_mm_and_si128) PORTATIL_OP(|,_mm_or_si128) PORTATIL_OP(^,_mm_xor_si128) PORTATIL_OP(+,_mm_add_epi32) PORTATIL_OP(-,_mm_sub_epi32)
    #undef PORTATIL_OP
    friend V operator<<(V a,int k){a.m=_mm_sll_epi32(a.m,_mm_cvtsi32_si128(k));return a;}
    friend V operator>>(V a,int k){a.m=_mm_srl_epi32(a.m,_mm_cvtsi32_si128(k));return a;}
#else
    #define PORTATIL_OP(op) friend V operator op(V a,V b){for(int j=0;j<4;j++)a.v[j]=a.v[j] op b.v[j];return a;}
    PORTATIL_OP(&) PORTATIL_OP(|) PORTATIL_OP(^) PORTATIL_OP(+) PORTATIL_OP(-)
    #undef PORTATIL_OP
    friend V operator<<(V a,int k){for(int j=0;j<4;j++)a.v[j]<<=k;return a;}
    friend V operator>>(V a,int k){for(int j=0;j<4;j++)a.v[j]>>=k;return a;}
#endif
    friend V operator-(V a){V z{};return z-a;}
    V& operator|=(V b){return *this=*this|b;}
    V& operator&=(V b){return *this=*this&b;}
    V& operator+=(V b){return *this=*this+b;}
    uint32_t& operator[](int j){return v[j];}
    uint32_t operator[](int j)const{return v[j];}
};
#endif
}

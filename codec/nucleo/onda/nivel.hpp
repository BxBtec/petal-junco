// Nivel de instrucciones del procesador, elegido una sola vez al arrancar.
// PETAL_SIMD=escalar|sse2|sse41|avx2 lo baja para ensayar; nunca lo sube.
#pragma once
#include <cstdlib>
#include <cstring>
#if defined(__x86_64__) || defined(_M_X64)
#define UNIVERSAL_X86 1
#include <immintrin.h>
#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#else
#include <cpuid.h>
#endif
#endif
// MSVC acepta cualquier intrínseco sin marcar la función; gcc y clang piden el atributo.
#if defined(_MSC_VER) && !defined(__clang__)
#define UNIVERSAL_PARA(x)
#define UNIVERSAL_DENTRO __forceinline
#define UNIVERSAL_FUERA __declspec(noinline)
#else
#define UNIVERSAL_PARA(x) __attribute__((target(x)))
#define UNIVERSAL_DENTRO inline __attribute__((always_inline))
#define UNIVERSAL_FUERA __attribute__((noinline))
#endif
#if defined(__clang__)
#define UNIVERSAL_DESPLEGAR _Pragma("clang loop unroll(full)")
#elif defined(__GNUC__)
#define UNIVERSAL_DESPLEGAR _Pragma("GCC unroll 64")
#else
#define UNIVERSAL_DESPLEGAR
#endif
namespace nivel {
enum Nivel{escalar=0,sse2=1,sse41=2,avx2=3};
inline int medir(){
    int n=escalar;
#ifdef UNIVERSAL_X86
    n=sse2;
    unsigned a=0,b=0,c=0,d=0;
#if defined(_MSC_VER) && !defined(__clang__)
    int r[4];__cpuid(r,0);const int tope=r[0];__cpuid(r,1);c=unsigned(r[2]);
#else
    const int tope=int(__get_cpuid_max(0,nullptr));__get_cpuid(1,&a,&b,&c,&d);
#endif
    if(c>>19&1)n=sse41;
    if(tope>=7 && (c>>27&1) && (c>>28&1)){
        // El sistema operativo tiene que guardar los registros de 256 bits.
#if defined(_MSC_VER) && !defined(__clang__)
        const unsigned long long x=_xgetbv(0);__cpuidex(r,7,0);b=unsigned(r[1]);
#else
        unsigned x,y;__asm__ volatile("xgetbv":"=a"(x),"=d"(y):"c"(0));__cpuid_count(7,0,a,b,c,d);
#endif
        if((x&6)==6 && (b>>5&1))n=avx2;
    }
#endif
    if(const char* s=std::getenv("PETAL_SIMD")){
        const char* v[]={"escalar","sse2","sse41","avx2"};
        for(int j=0;j<4;j++)if(!std::strcmp(s,v[j]) && j<n)n=j;
    }
    return n;
}
inline int actual=medir();
}

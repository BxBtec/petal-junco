// Lector de unidades. Sin biblioteca de C++, sin excepciones y con todas las tablas en enteros fijos.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#if defined(PETAL_SIN_SIMD)
 #define SIN_SIMD 1
#endif
#if defined(SIN_SIMD)
 #define ESCALAR 1
#elif defined(__aarch64__)
 #include <arm_neon.h>
 #define NEON 1
#elif defined(__x86_64__)
 #include <immintrin.h>
 #define X86 1
#else
 #define ESCALAR 1
#endif
#if defined(__ARM_FEATURE_CRC32)
 #include <arm_acle.h>
#endif
#if !defined(__clang__)
 #define __builtin_unpredictable(x) (x)
#endif
#define DENTRO inline __attribute__((always_inline))
#define ABRIR _Pragma("clang loop unroll(full) vectorize(disable)")
using I=int32_t;using U=uint32_t;using L=int64_t;using D=uint64_t;using B=uint8_t;using W=uint16_t;using H=int16_t;
#include "tablas_ta.hpp"
#include "tablas_q.hpp"
#include "fijas.inc"
constexpr int K=48,Q=21,COLCHON=4096,HOLGURA=64;constexpr D L0=D(1)<<31;
enum{CORTA=1,LITERAL=2,VACIA=4,REVES=8,CRUCE_CORTO=64,UNO=128};
template<class T> DENTRO T menor(T a,T b){return a<b?a:b;}
template<class T> DENTRO T mayor(T a,T b){return a>b?a:b;}
template<class T> DENTRO T lee(const void*p){T v;memcpy(&v,p,sizeof v);return v;}
template<class T> DENTRO void pone(void*p,T v){memcpy(p,&v,sizeof v);}
DENTRO I desz(U z){return I(z>>1)^-I(z&1);}
#ifdef CRC32C
constexpr U POLI=0x82F63B78u; // propuesta: el polinomio que SSE4.2 y ARMv8 tienen en una instrucción
#else
constexpr U POLI=0xEDB88320u;
#endif
struct TablaCRC{U t[8][256];constexpr TablaCRC():t{}{for(U i=0;i<256;i++){U c=i;for(int j=0;j<8;j++)c=(c>>1)^(POLI&(0u-(c&1)));t[0][i]=c;}for(U i=0;i<256;i++)for(int k=1;k<8;k++)t[k][i]=(t[k-1][i]>>8)^t[0][t[k-1][i]&255];}};
inline constexpr TablaCRC tabla_crc{};
static inline U crc_tabla(const B*p,size_t n,U c=~0u){c=~c;const auto&t=tabla_crc.t;for(;n>=8;n-=8,p+=8){const D v=lee<D>(p)^c;c=t[7][v&255]^t[6][v>>8&255]^t[5][v>>16&255]^t[4][v>>24&255]^t[3][v>>32&255]^t[2][v>>40&255]^t[1][v>>48&255]^t[0][v>>56];}
 for(;n;n--)c=(c>>8)^t[0][(c^*p++)&255];return ~c;}
static inline U crc(const B*p,size_t n,U c=0){c=~c; // static: cada ruta tiene la suya
#if defined(__ARM_FEATURE_CRC32)&&!defined(SIN_SIMD)
 #ifdef CRC32C
 for(;n>=8;n-=8,p+=8)c=__crc32cd(c,lee<D>(p));for(;n;n--)c=__crc32cb(c,*p++);
 #else
 for(;n>=8;n-=8,p+=8)c=__crc32d(c,lee<D>(p));for(;n;n--)c=__crc32b(c,*p++);
 #endif
#elif defined(CRC32C)&&defined(__SSE4_2__)&&defined(X86)
 D d=c;for(;n>=8;n-=8,p+=8)d=_mm_crc32_u64(d,lee<D>(p));c=U(d);for(;n;n--)c=_mm_crc32_u8(c,*p++);
#else
 #if defined(X86)&&defined(__PCLMUL__)&&!defined(CRC32C)
 if(n>=128){ // de a 64 bytes por multiplicación sin acarreo; el resto de 16 sale por tabla
  const auto L_=[](const B*q){return _mm_loadu_si128((const __m128i*)q);};const auto P=[](__m128i x,__m128i k){return _mm_xor_si128(_mm_clmulepi64_si128(x,k,0),_mm_clmulepi64_si128(x,k,0x11));};
  __m128i a=_mm_xor_si128(L_(p),_mm_cvtsi32_si128(I(c))),b=L_(p+16),d=L_(p+32),e=L_(p+48);const __m128i k=_mm_set_epi64x(0x1c6e41596,0x154442bd4),z=_mm_set_epi64x(0x0ccaa009e,0x1751997d0);p+=64;n-=64;
  for(;n>=64;n-=64,p+=64){a=_mm_xor_si128(P(a,k),L_(p));b=_mm_xor_si128(P(b,k),L_(p+16));d=_mm_xor_si128(P(d,k),L_(p+32));e=_mm_xor_si128(P(e,k),L_(p+48));}
  a=_mm_xor_si128(P(a,z),b);a=_mm_xor_si128(P(a,z),d);a=_mm_xor_si128(P(a,z),e);for(;n>=16;n-=16,p+=16)a=_mm_xor_si128(P(a,z),L_(p));
  alignas(16) B r[16];_mm_store_si128((__m128i*)r,a);c=~crc_tabla(r,16);}
 #endif
 c=~crc_tabla(p,n,~c);
#endif
 return ~c;}
#define TEXTO_(x) #x
#define TEXTO(x) TEXTO_(x)
#define PEGAR_(a,b) a##b
#define PEGAR(a,b) PEGAR_(a,b)
struct Ruta{const char*nombre;size_t (*mesa)(int);int (*leer)(void*,const B*,size_t,int,int,U,B*);}; // leer: pares, o un error negativo

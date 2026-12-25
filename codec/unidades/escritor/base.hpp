// Escritor de unidades: tipos, tablas y cuentas por muestra. NEON, SSE2 y portátil dan los mismos bytes:
// las sumas largas son enteras y lo que va en coma flotante sigue un orden fijo, sin fusionar productos (-ffp-contract=off).
#pragma once
#include <cstdint>
#include <cstring>
#include <bit>
#include <algorithm>
#if defined(PETAL_SIN_SIMD)
#define SIN_SIMD 1
#endif
#if !defined(__clang__)
#define __builtin_unpredictable(x) (x)
#endif
#if defined(__aarch64__)&&!defined(SIN_SIMD)
#include <arm_neon.h>
#include <arm_acle.h>
#define CON_NEON 1
#elif defined(__SSE2__)&&!defined(SIN_SIMD)
#include <emmintrin.h>
#define CON_SSE2 1
#endif
using I=int32_t;using U=uint32_t;using L=int64_t;using D=uint64_t;using B=uint8_t;using W=uint16_t;using S16=int16_t;using F=float;
#include "../lector/tablas_ta.hpp"
#include "../lector/tablas_q.hpp"
#include "tablas_fijas.hpp"
#define DESENROLLAR _Pragma("clang loop unroll(full)")
#define ENLINEA __attribute__((always_inline)) inline
#define APARTE __attribute__((noinline))
constexpr int K=48,Q=21,NM=2048,VEN=128,NV=NM/VEN,MARGEN=64;
constexpr double E21=1./(1<<21);
// log2 propio: 256 tramos con recta, calculado al compilar
struct Logs{double v[257];float f[257];W q[257];int cq[K][QMAX*2+1],cn[K+1],largo[7],del[256];
    static constexpr double lg(double x){double r=0;while(x>=2){x/=2;r+=1;}while(x<1){x*=2;r-=1;}double p=.5;for(int i=0;i<50;i++){x*=x;if(x>=2){x/=2;r+=p;}p/=2;}return r;}
    constexpr Logs():v{},f{},q{},cq{},cn{},largo{},del{}{for(int i=0;i<=256;i++){v[i]=lg(1+i/256.);f[i]=float(v[i]);q[i]=W(v[i]*256+.5);}
        for(int k=0;k<K;k++)for(int i=0;i<=2*QMAX;i++)cq[k][i]=int(16*(12-lg(frec_q[k][i]))+.5);for(int i=0;i<=K;i++)cn[i]=int(16*(12-lg(frec_n[i]))+.5);
        for(int i=0;i<7;i++)largo[i]=int(16*(11-lg(frecuencias_largo[i]))+.5);for(int i=0;i<256;i++)del[i]=int(16*(11-lg(frecuencias_delta[i]))+.5);}
};
inline constexpr Logs LG;
ENLINEA double lg2(double x){D u=std::bit_cast<D>(x);const int e=int(u>>52)-1023,i=u>>44&255;const double m=std::bit_cast<double>((u&((D(1)<<44)-1))|0x3ff0000000000000ull)-1;return e+(LG.v[i]+(LG.v[i+1]-LG.v[i])*(m*256));}
ENLINEA int lgq(D x){// log2 en 1/256; x>0
    const int e=63-std::countl_zero(x);const int i=e>=8?int(x>>(e-8)&255):int(x<<(8-e)&255);return e*256+LG.q[i];}
ENLINEA U zig(I x){return U(x)*2u^(0u-(U(x)>>31));}
// ---- CRC-32 ----
#if defined(CON_NEON)&&defined(__ARM_FEATURE_CRC32)
inline U crc(const B* p,size_t n,U c=0){c=~c;for(;n>=8;n-=8,p+=8){D v;std::memcpy(&v,p,8);c=__crc32d(c,v);}for(;n;n--)c=__crc32b(c,*p++);return ~c;}
#else
struct Crc{U t[6][2048];constexpr Crc():t{}{for(U i=0;i<256;i++){U c=i;for(int k=0;k<8;k++)c=c&1?0xEDB88320u^(c>>1):c>>1;t[0][i]=c;}// t[5]: últimos 9 bits; cada tabla adelanta los que quedan detrás
        auto un=[&](D v){U c=0;for(int i=0;i<64;i++){c=((c^U(v))&1?0xEDB88320u:0)^(c>>1);v>>=1;}return c;};
        U b[64]{};for(int i=0;i<64;i++)b[i]=un(D(1)<<i);for(int g=0;g<6;g++)for(int i=1;i<2048;i++){const int l=std::countr_zero(U(i));t[g][i]=t[g][i&(i-1)]^(11*g+l<64?b[11*g+l]:0);if(!(i&(i-1)))t[g][i]=11*g+l<64?b[11*g+l]:0;}}};
struct Crc1{U t[256];constexpr Crc1():t{}{for(U i=0;i<256;i++){U c=i;for(int k=0;k<8;k++)c=c&1?0xEDB88320u^(c>>1):c>>1;t[i]=c;}}};
inline constexpr Crc CR;inline constexpr Crc1 CR1;// seis tablas de 11 bits por cada 64
inline U crc(const B* p,size_t n,U c=0){c=~c;for(;n>=8;n-=8,p+=8){D v;std::memcpy(&v,p,8);v^=c;c=CR.t[0][v&2047]^CR.t[1][v>>11&2047]^CR.t[2][v>>22&2047]^CR.t[3][v>>33&2047]^CR.t[4][v>>44&2047]^CR.t[5][v>>55];}
    for(;n;n--)c=CR1.t[(c^*p++)&255]^c>>8;return ~c;}
#endif
// ---- Entrada ----
inline void abrir16(const B* q,int n,I* __restrict u,I* __restrict v){const S16* w=(const S16*)q;int i=0;
#ifdef CON_NEON
    for(;i+8<=n;i+=8){int16x8x2_t a=vld2q_s16(w+2*i);vst1q_s32(u+i,vmovl_s16(vget_low_s16(a.val[0])));vst1q_s32(u+i+4,vmovl_high_s16(a.val[0]));vst1q_s32(v+i,vmovl_s16(vget_low_s16(a.val[1])));vst1q_s32(v+i+4,vmovl_high_s16(a.val[1]));}
#elif defined(CON_SSE2)
    for(;i+4<=n;i+=4){__m128i a=_mm_loadu_si128((const __m128i*)(w+2*i));_mm_storeu_si128((__m128i*)(u+i),_mm_srai_epi32(_mm_slli_epi32(a,16),16));_mm_storeu_si128((__m128i*)(v+i),_mm_srai_epi32(a,16));}
#else
    _Pragma("clang loop unroll_count(4)")
    for(;i<n;i++){U a;std::memcpy(&a,w+2*i,4);u[i]=S16(a);v[i]=I(a)>>16;}
#endif
    for(;i<n;i++){u[i]=w[2*i];v[i]=w[2*i+1];}}
inline void abrir24(const B* q,int n,I* __restrict u,I* __restrict v){int i=0;
#ifdef CON_NEON
    static const B t[16]={255,0,1,2,255,6,7,8,255,3,4,5,255,9,10,11};const uint8x16_t s=vld1q_u8(t);
    for(;i+4<=n-2;i+=4){int32x4_t a=vreinterpretq_s32_u8(vqtbl1q_u8(vld1q_u8(q+6*i),s)),b=vreinterpretq_s32_u8(vqtbl1q_u8(vld1q_u8(q+6*i+12),s));
        vst1q_s32(u+i,vshrq_n_s32(vreinterpretq_s32_s64(vzip1q_s64(vreinterpretq_s64_s32(a),vreinterpretq_s64_s32(b))),8));vst1q_s32(v+i,vshrq_n_s32(vreinterpretq_s32_s64(vzip2q_s64(vreinterpretq_s64_s32(a),vreinterpretq_s64_s32(b))),8));}
#endif
    _Pragma("clang loop unroll_count(4)")
    for(;i<n-1;i++){D a;std::memcpy(&a,q+6*i,8);u[i]=I(U(a)<<8)>>8;v[i]=I(U(a>>16))>>8;}
    for(;i<n;i++){const B* w=q+6*i;u[i]=I(U(w[0])<<8|U(w[1])<<16|U(w[2])<<24)>>8;v[i]=I(U(w[3])<<8|U(w[4])<<16|U(w[5])<<24)>>8;}}
// Suma por ventana del módulo de la segunda diferencia de izquierda, derecha, centro y diferencia. Mira cuatro muestras de cada 4·S.
template<int S> APARTE void curvatura(const I* u,const I* v,int n,U (*e)[4],int baja){// baja: corrimiento para que 24 bits no desborden
    for(int o=0,j=0;o<n;o+=VEN,j++){const I*a=u+o,*b=v+o;
#ifdef CON_NEON
        int32x4_t s0=vdupq_n_s32(0),s1=s0,s2=s0,s3=s0;const int32x4_t z=s0;
        for(int i=0;i<VEN;i+=4*S){int32x4_t p=vsubq_s32(vaddq_s32(vld1q_s32(a+i),vld1q_s32(a+i-2)),vshlq_n_s32(vld1q_s32(a+i-1),1)),q=vsubq_s32(vaddq_s32(vld1q_s32(b+i),vld1q_s32(b+i-2)),vshlq_n_s32(vld1q_s32(b+i-1),1));
            s0=vabaq_s32(s0,p,z);s1=vabaq_s32(s1,q,z);s2=vabaq_s32(s2,vhaddq_s32(p,q),z);s3=vabaq_s32(s3,p,q);}
        e[j][0]=U(vaddlvq_u32(vreinterpretq_u32_s32(s0))>>baja);e[j][1]=U(vaddlvq_u32(vreinterpretq_u32_s32(s1))>>baja);e[j][2]=U(vaddlvq_u32(vreinterpretq_u32_s32(s2))>>baja);e[j][3]=U(vaddlvq_u32(vreinterpretq_u32_s32(s3))>>baja);
#elif defined(CON_SSE2)
        __m128i s[4]={};auto ab=[](__m128i x){__m128i m=_mm_srai_epi32(x,31);return _mm_sub_epi32(_mm_xor_si128(x,m),m);};auto c=[](const I* p){return _mm_loadu_si128((const __m128i*)p);};
        for(int i=0;i<VEN;i+=4*S){__m128i p=_mm_sub_epi32(_mm_add_epi32(c(a+i),c(a+i-2)),_mm_slli_epi32(c(a+i-1),1)),q=_mm_sub_epi32(_mm_add_epi32(c(b+i),c(b+i-2)),_mm_slli_epi32(c(b+i-1),1));
            s[0]=_mm_add_epi32(s[0],ab(p));s[1]=_mm_add_epi32(s[1],ab(q));s[2]=_mm_add_epi32(s[2],ab(_mm_srai_epi32(_mm_add_epi32(p,q),1)));s[3]=_mm_add_epi32(s[3],ab(_mm_sub_epi32(p,q)));}
        for(int k=0;k<4;k++){alignas(16) U t[4];_mm_store_si128((__m128i*)t,s[k]);e[j][k]=U((D(t[0])+t[1]+t[2]+t[3])>>baja);}
#else
        D s0=0,s1=0,s2=0,s3=0;auto ab=[](I x){return U(x<0?-x:x);};
        for(int i=0;i<VEN;i+=4*S){const I*c=a+i,*d=b+i;I x1=c[-1],y1=d[-1],dx=x1-c[-2],dy=y1-d[-2];
            #pragma clang loop unroll(full)
            for(int h=0;h<4;h++){const I x=c[h],y=d[h],ex=x-x1,ey=y-y1,p=ex-dx,q=ey-dy;x1=x;y1=y;dx=ex;dy=ey;s0+=ab(p);s1+=ab(q);s2+=ab((p+q)>>1);s3+=ab(p-q);}}
        e[j][0]=U(s0>>baja);e[j][1]=U(s1>>baja);e[j][2]=U(s2>>baja);e[j][3]=U(s3>>baja);
#endif
    }}
// Unión de los módulos: acota el mayor (a menos del doble) y conserva los bits bajos en cero
inline U alturas(const I* x,int n){int i=0;
#ifdef CON_NEON
    int32x4_t s=vdupq_n_s32(0),t=s;for(;i<n;i+=8){s=vorrq_s32(s,vabsq_s32(vld1q_s32(x+i)));t=vorrq_s32(t,vabsq_s32(vld1q_s32(x+i+4)));}const uint64x2_t w=vreinterpretq_u64_s32(vorrq_s32(s,t));const D v=vgetq_lane_u64(w,0)|vgetq_lane_u64(w,1);return U(v)|U(v>>32);
#else
    U a=0,b=0;for(;i<n;i+=4){const I p=x[i],q=x[i+1],r=x[i+2],s=x[i+3];a|=U(p<0?-p:p);b|=U(q<0?-q:q);a|=U(r<0?-r:r);b|=U(s<0?-s:s);}return a|b;
#endif
}
// Centro (u+v)>>1 y diferencia u-v
inline void centro(const I* __restrict u,const I* __restrict v,int n,I* __restrict m){int i=0;
#ifdef CON_NEON
    for(;i<n;i+=8){vst1q_s32(m+i,vhaddq_s32(vld1q_s32(u+i),vld1q_s32(v+i)));vst1q_s32(m+i+4,vhaddq_s32(vld1q_s32(u+i+4),vld1q_s32(v+i+4)));}
#endif
    _Pragma("clang loop unroll_count(4)")
    for(;i<n;i++)m[i]=(u[i]+v[i])>>1;}
inline void diferencia(const I* __restrict u,const I* __restrict v,int n,I* __restrict m){
    _Pragma("clang loop unroll_count(4)")
    for(int i=0;i<n;i++)m[i]=u[i]-v[i];}
// z=(x·2^sube)·peso/2^31 redondeado; el peso es recto entre centros de ventana. g: pesos en los centros, con uno repetido en cada punta (b+2).
// Guarda la primera diferencia de z en d y la energía de z cada 64 muestras; devuelve la unión de los módulos de las diferencias (en complemento a uno).
ENLINEA I peso_en(const I* g,int i){const int j=(i+VEN/2)/VEN,o=VEN*j-VEN/2;return g[j]+(i-o)*((g[j+1]-g[j])/VEN);}
ENLINEA I pesada(const I* x,const I* g,int sube,int i){return i<0?0:I((L(x[i])*peso_en(g,i)+(L(1)<<(30-sube)))>>(31-sube));}
// En la misma pasada deja la diferencia en 16 bits, redondeada con el corrimiento sy. En la ruta portátil van dos por palabra: y[i]+y[i-1]·2^32.
#if defined(CON_NEON)||defined(CON_SSE2)
using Y=S16;
#else
using Y=L;
#endif
template<bool ANCHO> APARTE U ponderar(const I* x,int n,const I* g,int sube,int sy,Y* y,I* dz,D* en){const int baja=31-sube;const L red=L(1)<<(baja-1);(void)red;(void)baja;U h=0;const I x0=pesada(x,g,sube,0),ry=sy?1<<(sy-1):0;(void)ry;
#ifdef CON_NEON
    int32x4_t un=vdupq_n_s32(0),ant=vdupq_n_s32(x0);const int32x4_t s=vdupq_n_s32(sube),ny=vdupq_n_s32(-sy);
#else
    I ant=x0;L ya=0;(void)ya;
#endif
    for(int i=0;i<n;){const int j=(i+VEN/2)/VEN;const I p=(g[j+1]-g[j])/VEN;I w=peso_en(g,i);const int i1=i+64;
#ifdef CON_NEON
        const I w0[4]={w,w+p,w+2*p,w+3*p};int32x4_t v=vld1q_s32(w0);const int32x4_t e=vdupq_n_s32(4*p);int64x2_t s0=vdupq_n_s64(0),s1=s0;
        for(;i<i1;i+=8){const int32x4_t v2=vaddq_s32(v,e);const int32x4_t a=vqrdmulhq_s32(vshlq_s32(vld1q_s32(x+i),s),v),c=vqrdmulhq_s32(vshlq_s32(vld1q_s32(x+i+4),s),v2);v=vaddq_s32(v2,e);
            const int32x4_t da=vsubq_s32(a,vextq_s32(ant,a,3)),dc=vsubq_s32(c,vextq_s32(a,c,3));ant=c;un=vorrq_s32(un,vorrq_s32(veorq_s32(da,vshrq_n_s32(da,31)),veorq_s32(dc,vshrq_n_s32(dc,31))));
            if constexpr(ANCHO){vst1q_s32(dz+i,da);vst1q_s32(dz+i+4,dc);}else vst1q_s16(y+i,vuzp1q_s16(vreinterpretq_s16_s32(vrshlq_s32(da,ny)),vreinterpretq_s16_s32(vrshlq_s32(dc,ny))));
            s0=vmlal_high_s32(vmlal_s32(s0,vget_low_s32(a),vget_low_s32(a)),a,a);s1=vmlal_high_s32(vmlal_s32(s1,vget_low_s32(c),vget_low_s32(c)),c,c);}
        *en++=D(vaddvq_s64(vaddq_s64(s0,s1)));
#else
        D s=0;for(;i<i1;i+=2){const I a=I((L(x[i])*w+red)>>baja),c=a-ant;w+=p;s+=D(L(a)*a);h|=U(c^(c>>31));ant=I((L(x[i+1])*w+red)>>baja);w+=p;const I f=ant-a;s+=D(L(ant)*ant);h|=U(f^(f>>31));
            if constexpr(ANCHO){dz[i]=c;dz[i+1]=f;continue;}
#ifdef CON_SSE2
            y[i]=S16((c+ry)>>sy);y[i+1]=S16((f+ry)>>sy);}
#else
            const L q=(c+ry)>>sy;y[i]=q+L(D(ya)<<32);ya=(f+ry)>>sy;y[i+1]=ya+L(D(q)<<32);}
#endif
        *en++=s;
#endif
    }
#ifdef CON_NEON
    const uint64x2_t w=vreinterpretq_u64_s32(un);const D v=vgetq_lane_u64(w,0)|vgetq_lane_u64(w,1);h=U(v)|U(v>>32);
#endif
    return h;}
// R[j]=suma de z[i]·zb[i-j], i en [i0,i1), para j<lags (múltiplo de 4). |y|<=8192 e i1-i0 múltiplo de 8: 128 productos entran en 4 carriles de 32.
inline void correlar(const Y* z,const Y* zb,int i0,int i1,int lags,L* R){
#if defined(CON_NEON)
    for(int j=0;j<lags;j+=4){int64x2_t t0=vdupq_n_s64(0),t1=t0,t2=t0,t3=t0;const S16* y=zb-j;
        for(int o=i0;o<i1;){const int f=std::min(i1,o+128);int32x4_t s0=vdupq_n_s32(0),s1=s0,s2=s0,s3=s0;
            for(;o<f;o+=8){const int16x8_t a=vld1q_s16(z+o);const int16x4_t l=vget_low_s16(a);
                #define P_(s,k) {const int16x8_t c=vld1q_s16(y+o-k);s=vmlal_high_s16(vmlal_s16(s,l,vget_low_s16(c)),a,c);}
                P_(s0,0)P_(s1,1)P_(s2,2)P_(s3,3)
                #undef P_
            }
            t0=vpadalq_s32(t0,s0);t1=vpadalq_s32(t1,s1);t2=vpadalq_s32(t2,s2);t3=vpadalq_s32(t3,s3);}
        R[j]=vaddvq_s64(t0);R[j+1]=vaddvq_s64(t1);R[j+2]=vaddvq_s64(t2);R[j+3]=vaddvq_s64(t3);}
#elif defined(CON_SSE2)
    for(int j=0;j<lags;j+=4){L t[4]{};const S16* y=zb-j;
        for(int o=i0;o<i1;){const int f=std::min(i1,o+128);__m128i s0=_mm_setzero_si128(),s1=s0,s2=s0,s3=s0;
            for(;o<f;o+=8){const __m128i a=_mm_loadu_si128((const __m128i*)(z+o));
                #define P_(s,k) s=_mm_add_epi32(s,_mm_madd_epi16(a,_mm_loadu_si128((const __m128i*)(y+o-k))));
                P_(s0,0)P_(s1,1)P_(s2,2)P_(s3,3)
                #undef P_
            }
            alignas(16) I v[4];
            #define P_(s,k) _mm_store_si128((__m128i*)v,s);t[k]+=L(v[0])+v[1]+v[2]+v[3];
            P_(s0,0)P_(s1,1)P_(s2,2)P_(s3,3)
            #undef P_
        }
        std::copy_n(t,4,R+j);}
#else
    // un producto da dos rezagos; cada 16 se separan las mitades
    for(int j=0;j<lags;j+=8){L t[8]{};const L* y=zb-j;
        for(int o=i0;o<i1;){const int f=std::min(i1,o+16);L a=0,b=0,c=0,d=0;
            for(;o<f;o+=8){
                #define P_(h) {const L v=I(z[o+h]);a+=v*y[o+h];b+=v*y[o+h-2];c+=v*y[o+h-4];d+=v*y[o+h-6];}
                P_(0)P_(1)P_(2)P_(3)P_(4)P_(5)P_(6)P_(7)
                #undef P_
            }
            #define P_(s,k) t[k]+=I(s);t[k+1]+=(s-I(s))>>32;
            P_(a,0)P_(b,2)P_(c,4)P_(d,6)
            #undef P_
        }
        for(int k=0;k<8&&j+k<lags;k++)R[j+k]=t[k];}
#endif
}
// Lo mismo con 32 bits y sumas de 64; |z|<2^25
APARTE void correlar32(const I* z,int i0,int i1,int lags,L* R){
    for(int j=0;j<lags;j+=4){const I* y=z-j;
#ifdef CON_NEON
        int64x2_t s[8];for(auto& v:s)v=vdupq_n_s64(0);
        for(int o=i0;o<i1;o+=4){const int32x4_t a=vld1q_s32(z+o);const int32x2_t l=vget_low_s32(a);
            DESENROLLAR for(int k=0;k<4;k++){const int32x4_t c=vld1q_s32(y+o-k);s[2*k]=vmlal_s32(s[2*k],l,vget_low_s32(c));s[2*k+1]=vmlal_high_s32(s[2*k+1],a,c);}}
        for(int k=0;k<4;k++)R[j+k]=vaddvq_s64(vaddq_s64(s[2*k],s[2*k+1]));
#else
        L a=0,b=0,c=0,d=0;for(int o=i0;o<i1;o+=4){
            #pragma clang loop unroll(full) vectorize(disable)
            for(int h=0;h<4;h++){const L v=z[o+h];a+=v*y[o+h];b+=v*y[o+h-1];c+=v*y[o+h-2];d+=v*y[o+h-3];}}
        R[j]=a;R[j+1]=b;R[j+2]=c;R[j+3]=d;
#endif
    }}
// Residuo por peso de ventana, recortado a ±8191, para medir el parecido entre canales
inline void emparejar(const I* r,int desde,int n,const F* g,Y* y){L ant=0;(void)ant;std::memset(y,0,sizeof(Y)*desde);
    for(int o=0;o<n;o+=VEN){const F w=g[o/VEN];int i=std::max(o,desde);const int f=o+VEN;
#ifdef CON_NEON
        for(;i<f&&i&7;i++)y[i]=S16(std::clamp(I(F(r[i])*w),-8191,8191));const int16x8_t m=vdupq_n_s16(8191);
        for(;i<f;i+=8)vst1q_s16(y+i,vmaxq_s16(vminq_s16(vcombine_s16(vqmovn_s32(vcvtq_s32_f32(vmulq_n_f32(vcvtq_f32_s32(vld1q_s32(r+i)),w))),vqmovn_s32(vcvtq_s32_f32(vmulq_n_f32(vcvtq_f32_s32(vld1q_s32(r+i+4)),w)))),m),vnegq_s16(m)));
#elif defined(CON_SSE2)
        for(;i<f;i++)y[i]=S16(std::clamp(I(F(r[i])*w),-8191,8191));
#else
        for(;i<f;i++){const L v=std::clamp(I(F(r[i])*w),-8191,8191);y[i]=v+L(D(ant)<<32);ant=v;}
#endif
    }}
// b -= filtro centrado de a, desde la muestra dada; a tiene ceros a los lados
template<int R> APARTE void cruzar_(const I* __restrict a,I* __restrict b,int n,int desde,const int* q,int des,bool corto){const L s=(1LL<<des)>>1;int i=desde;
#ifdef CON_NEON
    if(corto){const int32x4_t s4=vdupq_n_s32(I(s)),d4=vdupq_n_s32(-des);for(;i+4<=n;i+=4){int32x4_t v=s4;DESENROLLAR for(int j=0;j<R;j++)v=vmlaq_n_s32(v,vld1q_s32(a+i+j-R/2),q[j]);vst1q_s32(b+i,vsubq_s32(vld1q_s32(b+i),vshlq_s32(v,d4)));}}
#endif
    if(corto)for(;i<n;i++){U v=U(s);
        #pragma clang loop unroll(full) vectorize(disable)
        for(int j=0;j<R;j++)v+=U(q[j])*U(a[i+j-R/2]);b[i]=I(U(b[i])-U(I(v)>>des));}
    for(;i<n;i++){L v=s;
        #pragma clang loop unroll(full) vectorize(disable)
        for(int j=0;j<R;j++)v+=L(q[j])*a[i+j-R/2];b[i]=I(U(b[i])-U(v>>des));}}
// Unión de los módulos de la primera y la segunda diferencia, desde la tercera muestra
inline void quiebres(const I* x,int n,U& d1,U& d2){U a=0,b=0;int i=2;
#ifdef CON_NEON
    int32x4_t s=vdupq_n_s32(0),t=s;for(;i+4<=n;i+=4){const int32x4_t q=vld1q_s32(x+i-1),p=vsubq_s32(vld1q_s32(x+i),q),r=vsubq_s32(p,vsubq_s32(q,vld1q_s32(x+i-2)));s=vorrq_s32(s,vabsq_s32(p));t=vorrq_s32(t,vabsq_s32(r));}
    U v[4];vst1q_u32(v,vreinterpretq_u32_s32(s));a=v[0]|v[1]|v[2]|v[3];vst1q_u32(v,vreinterpretq_u32_s32(t));b=v[0]|v[1]|v[2]|v[3];
#endif
    for(;i<n;i++){const I p=x[i]-x[i-1],r=p-(x[i-1]-x[i-2]);a|=U(p<0?-p:p);b|=U(r<0?-r:r);}const I p=n>1?x[1]-x[0]:0;d1=a|U(p<0?-p:p);d2=b;}
// k bits bajos de cada residuo, seguidos: 32 por vuelta dan k palabras
template<int KB> APARTE void crudos(const U* p,int q,U* s){for(int o=0;o<q;o+=32,p+=32){D v=0;
        #pragma clang loop unroll(full) vectorize(disable)
        for(int i=0;i<32;i++){const int nb=(i*KB)&31;v|=D(p[i]&((1u<<KB)-1))<<nb;if(nb+KB>=32){*s++=U(v);v>>=32;}}}}
// ---- Residuo de un filtro, con el redondeo del lector ----
// Z: en vez del residuo deja su zigzag y, en s, la suma de cada 32 (n múltiplo de 32)
#ifdef CON_NEON
template<bool Z> ENLINEA void dejar(I* r,int32x4_t v,uint64x2_t& t){if constexpr(Z){const uint32x4_t c=vreinterpretq_u32_s32(veorq_s32(vshlq_n_s32(v,1),vshrq_n_s32(v,31)));vst1q_u32((U*)r,c);t=vpadalq_u32(t,c);}else vst1q_s32(r,v);}
#endif
template<bool Z> ENLINEA void dejar(I* r,U v,D& t){if constexpr(Z){const U c=v*2u^U(I(v)>>31);*r=I(c);t+=c;}else *r=I(v);}
template<int R,bool Z> APARTE void resto_corto(const I* __restrict x,I* __restrict r,int n,const I* __restrict a,int qc,D* s){int i=0;D t=0;(void)t;
#ifdef CON_NEON
    uint64x2_t tt=vdupq_n_u64(0);const int32x4_t b=vdupq_n_s32(1<<(qc-1)),d=vdupq_n_s32(-qc);for(;i+16<=n;i+=16){int32x4_t s0=b,s1=b,s2=b,s3=b;// una carga sirve a cuatro grupos de salidas
        DESENROLLAR for(int j=-12;j<R;j++){const int32x4_t v=vld1q_s32(x+i-1-j);if(j>=0)s0=vmlaq_n_s32(s0,v,a[j]);if(j>=-4&&j+4<R)s1=vmlaq_n_s32(s1,v,a[j+4]);if(j>=-8&&j+8<R)s2=vmlaq_n_s32(s2,v,a[j+8]);if(j+12<R)s3=vmlaq_n_s32(s3,v,a[j+12]);}
        dejar<Z>(r+i,vsubq_s32(vld1q_s32(x+i),vshlq_s32(s0,d)),tt);dejar<Z>(r+i+4,vsubq_s32(vld1q_s32(x+i+4),vshlq_s32(s1,d)),tt);dejar<Z>(r+i+8,vsubq_s32(vld1q_s32(x+i+8),vshlq_s32(s2,d)),tt);dejar<Z>(r+i+12,vsubq_s32(vld1q_s32(x+i+12),vshlq_s32(s3,d)),tt);
        if(Z&&i&16){s[i>>5]=vaddvq_u64(tt);tt=vdupq_n_u64(0);}}
#else
    if constexpr(R>=4){// la mitad baja entra en 32 bits con signo: un producto sirve a dos salidas
        D p[R+1];for(int j=0;j<=R;j++)p[j]=(j<R?D(L(a[j])):0)+(D(L(j?a[j-1]:0))<<32);
        const D bb=D(1u<<(qc-1))|D(1u<<(qc-1))<<32;
        for(;i+4<=n;i+=4){D u=bb,v=bb;// u: salidas i+1 (baja) e i (alta); v: i+3 e i+2
            #pragma clang loop unroll(full) vectorize(disable)
            for(int m=-2;m<=R;m++){const D y=D(L(x[i-m]));if(m>=0)u+=y*p[m];if(m+2<=R)v+=y*p[m+2];}
            dejar<Z>(r+i+1,U(x[i+1])-U(I(U(u))>>qc),t);dejar<Z>(r+i,U(x[i])-U(I(U((u+0x80000000u)>>32))>>qc),t);dejar<Z>(r+i+3,U(x[i+3])-U(I(U(v))>>qc),t);dejar<Z>(r+i+2,U(x[i+2])-U(I(U((v+0x80000000u)>>32))>>qc),t);
            if(Z&&(i&28)==28){s[i>>5]=t;t=0;}}}
#endif
    for(;i<n;i++){U e=1u<<(qc-1);for(int j=0;j<R;j++)e+=U(a[j])*U(x[i-1-j]);dejar<Z>(r+i,U(x[i])-U(I(e)>>qc),t);if(Z&&(i&31)==31){s[i>>5]=t;t=0;}}}
template<int R,bool Z> APARTE void resto_largo(const I* __restrict x,I* __restrict r,int n,const I* __restrict a,D* s){int i=0;D t=0;(void)t;
#ifdef CON_NEON
    uint64x2_t tt=vdupq_n_u64(0);const int64x2_t b=vdupq_n_s64(1<<(Q-1));for(;i+16<=n;i+=16){int64x2_t e[8]={b,b,b,b,b,b,b,b};
        DESENROLLAR for(int j=-12;j<R;j++){const int32x4_t v=vld1q_s32(x+i-1-j);DESENROLLAR for(int h=0;h<4;h++)if(j+4*h>=0&&j+4*h<R){e[2*h]=vmlal_n_s32(e[2*h],vget_low_s32(v),a[j+4*h]);e[2*h+1]=vmlal_high_n_s32(e[2*h+1],v,a[j+4*h]);}}
        DESENROLLAR for(int h=0;h<4;h++)dejar<Z>(r+i+4*h,vsubq_s32(vld1q_s32(x+i+4*h),vshrn_high_n_s64(vshrn_n_s64(e[2*h],Q),e[2*h+1],Q)),tt);
        if(Z&&i&16){s[i>>5]=vaddvq_u64(tt);tt=vdupq_n_u64(0);}}
#else
    if constexpr(R>=4)for(;i+4<=n;i+=4){L s0=1<<(Q-1),s1=s0,s2=s0,s3=s0;
        #pragma clang loop unroll(full) vectorize(disable)
        for(int m=-2;m<=R;m++){const L v=x[i-m];if(m>=1)s0+=v*a[m-1];if(m>=0&&m<R)s1+=v*a[m];if(m>=-1&&m+1<R)s2+=v*a[m+1];if(m+2<R)s3+=v*a[m+2];}
        dejar<Z>(r+i,U(x[i])-U(s0>>Q),t);dejar<Z>(r+i+1,U(x[i+1])-U(s1>>Q),t);dejar<Z>(r+i+2,U(x[i+2])-U(s2>>Q),t);dejar<Z>(r+i+3,U(x[i+3])-U(s3>>Q),t);if(Z&&(i&28)==28){s[i>>5]=t;t=0;}}
#endif
    for(;i<n;i++){L e=1<<(Q-1);for(int j=0;j<R;j++)e+=L(a[j])*x[i-1-j];dejar<Z>(r+i,U(x[i])-U(e>>Q),t);if(Z&&(i&31)==31){s[i>>5]=t;t=0;}}}
template<int R> APARTE bool entra_(const I* x,int n,const I* b){// suma exacta en 64 bits: ¿toda muestra entra en 32 con signo, con lugar para el redondeo?
    int i=0;
#ifdef CON_NEON
    const int64x2_t t=vdupq_n_s64(2147450000);for(;i+4<=n;i+=4){int64x2_t lo=vdupq_n_s64(0),hi=lo;
        DESENROLLAR for(int j=0;j<R;j++){int32x4_t v=vld1q_s32(x+i-1-j);lo=vmlal_n_s32(lo,vget_low_s32(v),b[j]);hi=vmlal_high_n_s32(hi,v,b[j]);}
        uint64x2_t m=vorrq_u64(vcgtq_s64(vabsq_s64(lo),t),vcgtq_s64(vabsq_s64(hi),t));if(vgetq_lane_u64(m,0)|vgetq_lane_u64(m,1))return false;}
#endif
    for(;i<n;i++){L s=0;
        #pragma clang loop unroll(full) vectorize(disable)
        for(int j=0;j<R;j++)s+=L(b[j])*x[i-1-j];if(s>2147450000||s<-2147450000)return false;}
    return true;}
#define POR_ORDEN(n,X) switch(((n)+3)/4){X(0)X(4)X(8)X(12)X(16)X(20)X(24)X(28)X(32)X(36)X(40)X(44)X(48)}
template<bool Z> inline void resto(const I* x,I* r,int n,int ord,const I* a,const I* b,int qc,D* s=nullptr){
    #define X_(k) case k/4:qc?resto_corto<k,Z>(x,r,n,b,qc,s):resto_largo<k,Z>(x,r,n,a,s);break;
    POR_ORDEN(ord,X_)
    #undef X_
}
inline bool entra(const I* x,int n,int ord,const I* b){
    #define X_(k) case k/4:return entra_<k>(x,n,b);
    POR_ORDEN(ord,X_)
    #undef X_
    return false;}
// Zigzag y suma por bloque de 32
inline void doblar(const I* r,int n,U* z,D* s){
    for(int o=0,j=0;o<n;o+=32,j++){
#ifdef CON_NEON
        uint64x2_t t=vdupq_n_u64(0);for(int i=0;i<32;i+=8){int32x4_t a=vld1q_s32(r+o+i),b=vld1q_s32(r+o+i+4);uint32x4_t c=vreinterpretq_u32_s32(veorq_s32(vshlq_n_s32(a,1),vshrq_n_s32(a,31))),d=vreinterpretq_u32_s32(veorq_s32(vshlq_n_s32(b,1),vshrq_n_s32(b,31)));vst1q_u32(z+o+i,c);vst1q_u32(z+o+i+4,d);t=vpadalq_u32(vpadalq_u32(t,c),d);}s[j]=vaddvq_u64(t);
#else
        D t=0;for(int i=0;i<32;i++){const U c=zig(r[o+i]);z[o+i]=c;t+=c;}s[j]=t;
#endif
    }}
// 16 parejas -> v·16+u; 255 si no entra
ENLINEA void parejas(const U* z,int k,B* w){
#ifdef CON_NEON
    const int32x4_t d=vdupq_n_s32(-k);auto g=[&](int i){return vqmovn_high_u32(vqmovn_u32(vshlq_u32(vld1q_u32(z+i),d)),vshlq_u32(vld1q_u32(z+i+4),d));};
    auto h=[&](int i){uint16x8_t a=g(i),b=g(i+8),u=vuzp1q_u16(a,b),v=vuzp2q_u16(a,b);return vorrq_u16(vsliq_n_u16(u,v,4),vcgtq_u16(vorrq_u16(u,v),vdupq_n_u16(15)));};
    vst1q_u8(w,vuzp1q_u8(vreinterpretq_u8_u16(h(0)),vreinterpretq_u8_u16(h(16))));
#elif defined(CON_SSE2)
    const __m128i d=_mm_cvtsi32_si128(k),t=_mm_set1_epi16(15),m=_mm_set1_epi32(0xffff),f=_mm_set1_epi16(255);
    auto g=[&](int i){auto c=[&](int j){__m128i x=_mm_srl_epi32(_mm_loadu_si128((const __m128i*)(z+i+j)),d);return x;};return _mm_packs_epi32(c(0),c(4));};// satura con signo: un valor de 2^31 en adelante da negativo y también se marca
    auto h=[&](int i){__m128i a=g(i),b=g(i+8);__m128i u=_mm_packs_epi32(_mm_srai_epi32(_mm_slli_epi32(a,16),16),_mm_srai_epi32(_mm_slli_epi32(b,16),16)),v=_mm_packs_epi32(_mm_srai_epi32(a,16),_mm_srai_epi32(b,16));
        __m128i o=_mm_or_si128(u,v),e=_mm_or_si128(_mm_cmpgt_epi16(o,t),_mm_srai_epi16(o,15));return _mm_and_si128(_mm_or_si128(_mm_or_si128(u,_mm_slli_epi16(v,4)),e),f);};(void)m;
    _mm_storeu_si128((__m128i*)w,_mm_packus_epi16(h(0),h(16)));
#else
    const D m=D(~0u>>k)*0x100000001ull;for(int i=0;i<16;i++){D x;std::memcpy(&x,z+2*i,8);x=x>>k&m;const D y=x|x>>28;w[i]=x&0xfffffff0fffffff0ull?255:B(y);}
#endif
}
// s[l]+=suma de t[w[i]][l]: ocho filas a la vez
ENLINEA void sumar8(const B* w,const W (*t)[8],U* s){
#ifdef CON_NEON
    uint16x8_t a=vld1q_u16(t[w[0]]);DESENROLLAR for(int i=1;i<16;i++)a=vaddq_u16(a,vld1q_u16(t[w[i]]));vst1q_u32(s,vaddw_u16(vld1q_u32(s),vget_low_u16(a)));vst1q_u32(s+4,vaddw_high_u16(vld1q_u32(s+4),a));
#elif defined(CON_SSE2)
    __m128i a=_mm_load_si128((const __m128i*)t[w[0]]);DESENROLLAR for(int i=1;i<16;i++)a=_mm_add_epi16(a,_mm_load_si128((const __m128i*)t[w[i]]));const __m128i z=_mm_setzero_si128();
    _mm_storeu_si128((__m128i*)s,_mm_add_epi32(_mm_loadu_si128((const __m128i*)s),_mm_unpacklo_epi16(a,z)));_mm_storeu_si128((__m128i*)(s+4),_mm_add_epi32(_mm_loadu_si128((const __m128i*)(s+4)),_mm_unpackhi_epi16(a,z)));
#else
    D a=0,b=0;
    #pragma clang loop unroll(full)
    for(int i=0;i<16;i++){D c[2];std::memcpy(c,t[w[i]],16);a+=c[0];b+=c[1];}// cuatro sumas de 16 bits por palabra
    for(int l=0;l<4;l++){s[l]+=U(a>>(16*l))&65535;s[4+l]+=U(b>>(16*l))&65535;}
#endif
}

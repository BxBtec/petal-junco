// Junco 1 con el mismo esfuerzo en su LPC: 32x32 a 64 bits, los dos canales juntos.
// Mismo contrato que onda::pair_restore. Las sumas son modulares en 64 bits, como el original.
#pragma once
#include "../../onda/nivel.hpp"
namespace petal::ruta::silbo::lectura::mas {
using namespace onda;
constexpr int HJ=48,TJ=256;
#ifdef UNIVERSAL_X86
struct Par{alignas(32) U z[8];};    // fila i y fila i-1; cada una es (a, -, b, -)
#define UNIVERSAL_P(p) reinterpret_cast<const __m128i*>(p)
// SSE2 sólo multiplica sin signo: se corren las muestras y los coeficientes en 2^31 y se descuenta
// 2^31 por la suma de las últimas R muestras, que se lleva al día con una resta y una suma.
template<int R,bool Signo>
UNIVERSAL_DENTRO void fila128(I* a,I* b,const I* r,const I* t,int n,const I* u,const I* v){
    alignas(16) U c[HJ][4];alignas(16) U h[HJ+TJ][4];
    constexpr U M=Signo?0u:0x80000000u;
    D su=0,sv=0;
    for(int j=0;j<R;j++){c[j][0]=U(u[j])^M;c[j][1]=0;c[j][2]=U(v[j])^M;c[j][3]=0;su+=D(L(u[j]));sv+=D(L(v[j]));}
    constexpr D bias=1u<<(Q-1);
    alignas(16) D arranque[2]={bias-(Signo?0:su<<31),bias-(Signo?0:sv<<31)},suma[2]{};
    for(int j=1;j<=R;j++){h[HJ-j][0]=U(a[-j])^M;h[HJ-j][1]=0;h[HJ-j][2]=U(b[-j])^M;h[HJ-j][3]=0;suma[0]+=h[HJ-j][0];suma[1]+=h[HJ-j][2];}
    const __m128i k=_mm_load_si128(UNIVERSAL_P(arranque)),m=_mm_set_epi32(0,int(M),0,int(M)),baja=_mm_set_epi32(0,-1,0,-1);
    __m128i s=_mm_load_si128(UNIVERSAL_P(suma)),x=_mm_load_si128(UNIVERSAL_P(h[HJ-1]));
    for(int f=0;f<n;f+=TJ){
        const int q=std::min(TJ,n-f);
        for(int i=0;i<q;i++){
            __m128i z=Signo?k:_mm_sub_epi64(k,_mm_slli_epi64(s,31));
            UNIVERSAL_DESPLEGAR
            for(int j=R-1;j>=1;j--)z=_mm_add_epi64(z,_mm_mul_epu32(_mm_load_si128(UNIVERSAL_P(h[HJ+i-1-j])),_mm_load_si128(UNIVERSAL_P(c[j]))));
            z=_mm_add_epi64(z,_mm_mul_epu32(x,_mm_load_si128(UNIVERSAL_P(c[0]))));
            const __m128i e=_mm_unpacklo_epi64(_mm_cvtsi32_si128(r[f+i]),_mm_cvtsi32_si128(t[f+i]));
            const __m128i y=_mm_add_epi32(_mm_srli_epi64(z,Q),e);
            a[f+i]=_mm_cvtsi128_si32(y);b[f+i]=_mm_cvtsi128_si32(_mm_unpackhi_epi64(y,y));
            x=_mm_and_si128(_mm_xor_si128(y,m),baja);
            if constexpr(!Signo)s=_mm_sub_epi64(_mm_add_epi64(s,x),_mm_load_si128(UNIVERSAL_P(h[HJ+i-R])));
            _mm_store_si128(reinterpret_cast<__m128i*>(h[HJ+i]),x);
        }
        std::memmove(h,h+q,sizeof h[0]*HJ);
    }
}
template<int R>
UNIVERSAL_FUERA void fila_sse2(I* a,I* b,const I* r,const I* t,int n,const I* u,const I* v){fila128<R,false>(a,b,r,t,n,u,v);}
template<int R>
UNIVERSAL_PARA("sse4.1") UNIVERSAL_FUERA void fila_sse41(I* a,I* b,const I* r,const I* t,int n,const I* u,const I* v){
    alignas(16) I c[HJ][4];alignas(16) I h[HJ+TJ][4];
    for(int j=0;j<R;j++){c[j][0]=u[j];c[j][1]=0;c[j][2]=v[j];c[j][3]=0;}
    for(int j=1;j<=R;j++){h[HJ-j][0]=a[-j];h[HJ-j][1]=0;h[HJ-j][2]=b[-j];h[HJ-j][3]=0;}
    const __m128i k=_mm_set1_epi64x(1<<(Q-1));__m128i x=_mm_load_si128(UNIVERSAL_P(h[HJ-1]));
    for(int f=0;f<n;f+=TJ){
        const int q=std::min(TJ,n-f);
        for(int i=0;i<q;i++){
            __m128i z=k;
            UNIVERSAL_DESPLEGAR
            for(int j=R-1;j>=1;j--)z=_mm_add_epi64(z,_mm_mul_epi32(_mm_load_si128(UNIVERSAL_P(h[HJ+i-1-j])),_mm_load_si128(UNIVERSAL_P(c[j]))));
            z=_mm_add_epi64(z,_mm_mul_epi32(x,_mm_load_si128(UNIVERSAL_P(c[0]))));
            const __m128i e=_mm_unpacklo_epi64(_mm_cvtsi32_si128(r[f+i]),_mm_cvtsi32_si128(t[f+i]));
            x=_mm_add_epi32(_mm_srli_epi64(z,Q),e);
            a[f+i]=_mm_cvtsi128_si32(x);b[f+i]=_mm_extract_epi32(x,2);
            _mm_store_si128(reinterpret_cast<__m128i*>(h[HJ+i]),x);
        }
        std::memmove(h,h+q,sizeof h[0]*HJ);
    }
}
template<int R>
UNIVERSAL_PARA("avx2") UNIVERSAL_FUERA void fila_avx2(I* a,I* b,const I* r,const I* t,int n,const I* u,const I* v){
    alignas(32) I c[HJ/2][8]{};alignas(32) I h[HJ+TJ][8]{};
    for(int j=0;j<R;j++){c[j/2][4*(j&1)]=u[j];c[j/2][4*(j&1)+2]=v[j];}
    for(int j=1;j<=R;j++){h[HJ-j][0]=a[-j];h[HJ-j][2]=b[-j];h[HJ-j][4]=a[-j-1];h[HJ-j][6]=b[-j-1];}
    const __m256i k=_mm256_set_epi64x(0,0,1<<(Q-1),1<<(Q-1));
    __m256i w=_mm256_load_si256(reinterpret_cast<const __m256i*>(h[HJ-1]));
    for(int f=0;f<n;f+=TJ){
        const int q=std::min(TJ,n-f);
        for(int i=0;i<q;i++){
            __m256i z=k;
            UNIVERSAL_DESPLEGAR
            for(int j=R/2-1;j>=1;j--)z=_mm256_add_epi64(z,_mm256_mul_epi32(_mm256_load_si256(reinterpret_cast<const __m256i*>(h[HJ+i-1-2*j])),_mm256_load_si256(reinterpret_cast<const __m256i*>(c[j]))));
            z=_mm256_add_epi64(z,_mm256_mul_epi32(w,_mm256_load_si256(reinterpret_cast<const __m256i*>(c[0]))));
            const __m128i g=_mm_add_epi64(_mm256_castsi256_si128(z),_mm256_extracti128_si256(z,1));
            const __m128i e=_mm_unpacklo_epi64(_mm_cvtsi32_si128(r[f+i]),_mm_cvtsi32_si128(t[f+i]));
            const __m128i x=_mm_add_epi32(_mm_srli_epi64(g,Q),e);
            a[f+i]=_mm_cvtsi128_si32(x);b[f+i]=_mm_extract_epi32(x,2);
            w=_mm256_inserti128_si256(_mm256_castsi128_si256(x),_mm256_castsi256_si128(w),1);
            _mm256_store_si256(reinterpret_cast<__m256i*>(h[HJ+i]),w);
        }
        std::memmove(h,h+q,sizeof h[0]*HJ);
    }
}
// Muestras de 16 bits: cada coeficiente se parte en 11 bits bajos con signo y el resto, c = bajo + 2048*alto,
// y pmaddwd suma dos retardos por operación. Con Q=21, (B + 2048*A + 2^20)>>21 = (A + ((B+2^20)>>11))>>10, todo en 32 bits.
// Se comprueba antes que las dos sumas entren; si una muestra no entra en 16 bits, ese tramo lo rehace el camino de 32.
struct Partido{alignas(32) std::int16_t c[HJ/2][8];bool apto;};
static_assert(Q==21);
template<int R>
inline void partir(const I* u,const I* v,Partido& p){
    p.apto=true;
    for(int l=0;l<2;l++){
        const I* w=l?v:u;L suma=0;
        for(int j=0;j<R;j++){
            const L c=w[j],bajo=((c+1024)&2047)-1024,alto=(c-bajo)>>11;suma+=alto<0?-alto:alto;
            p.c[j/2][4*l+(j&1)]=std::int16_t(bajo);p.c[j/2][4*l+2+(j&1)]=std::int16_t(alto);
        }
        p.apto&=suma<=65000 && suma>=0;     // con esta cota, cada alto entra en 16 bits o suma más de 32767
        for(int j=0;j<R;j++){const L c=w[j];p.apto&=c>=-(1<<26)+2048 && c<(1<<26)-2048;}
    }
}
constexpr int TC=128;
UNIVERSAL_DENTRO __m128i cerrar(__m128i z,__m128i e){  // (B,A) por canal -> muestra, repetida en los dos lugares
    const __m128i y=_mm_srai_epi32(_mm_add_epi32(z,_mm_shuffle_epi32(_mm_srai_epi32(z,11),_MM_SHUFFLE(2,2,0,0))),10);
    return _mm_add_epi32(_mm_shuffle_epi32(y,_MM_SHUFFLE(3,3,1,1)),e);
}
UNIVERSAL_DENTRO bool entra(__m128i m){return _mm_movemask_epi8(_mm_cmpeq_epi32(_mm_srli_epi32(m,15),_mm_setzero_si128()))==0xffff;}
inline bool historia(const I* a,const I* b,int R,__m128i* h,int paso){ // h[-j] = muestras -j y -j-1
    I m=0;
    for(int j=1;j<=R;j++){
        m|=(a[-j]^(a[-j]>>31))|(b[-j]^(b[-j]>>31));
        const I x=j<R?a[-j-1]:0,y=j<R?b[-j-1]:0,p=I(U(uint16_t(a[-j]))|(U(x)<<16)),q=I(U(uint16_t(b[-j]))|(U(y)<<16));
        _mm_store_si128(h-j*paso,_mm_set_epi32(q,q,p,p));
    }
    return !(m>>15);
}
// Devuelve cuántas muestras quedaron hechas.
template<int R>
UNIVERSAL_FUERA int corta_sse2(I* a,I* b,const I* r,const I* t,int n,const Partido& p){
    __m128i h[HJ+TC];I f[2*TC];
    if(!historia(a,b,R,h+HJ,1))return 0;
    const __m128i bias=_mm_set_epi32(0,1<<(Q-1),0,1<<(Q-1)),baja=_mm_set1_epi32(65535);
    for(int i=0;i<n;){
        const int q=std::min(TC,n-i);__m128i x=_mm_load_si128(h+HJ-1),m=_mm_setzero_si128();
        for(int k=0;k<q;k++){
            __m128i z=bias;
            UNIVERSAL_DESPLEGAR
            for(int j=R/2-1;j>=1;j--)z=_mm_add_epi32(z,_mm_madd_epi16(_mm_load_si128(h+HJ+k-1-2*j),_mm_load_si128(UNIVERSAL_P(p.c[j]))));
            z=_mm_add_epi32(z,_mm_madd_epi16(x,_mm_load_si128(UNIVERSAL_P(p.c[0]))));
            const __m128i e=_mm_shuffle_epi32(_mm_unpacklo_epi32(_mm_cvtsi32_si128(r[i+k]),_mm_cvtsi32_si128(t[i+k])),_MM_SHUFFLE(1,1,0,0)),y=cerrar(z,e);
            m=_mm_or_si128(m,_mm_xor_si128(y,_mm_srai_epi32(y,31)));
            _mm_storel_epi64(reinterpret_cast<__m128i*>(f+2*k),_mm_shuffle_epi32(y,_MM_SHUFFLE(3,1,2,0)));
            x=_mm_or_si128(_mm_slli_epi32(x,16),_mm_and_si128(y,baja));_mm_store_si128(h+HJ+k,x);
        }
        if(!entra(m))return i;
        for(int k=0;k<q;k++){a[i+k]=f[2*k];b[i+k]=f[2*k+1];}
        std::memmove(h,h+q,sizeof h[0]*HJ);i+=q;
    }
    return n;
}
template<int R>
UNIVERSAL_PARA("avx2") UNIVERSAL_FUERA int corta_avx2(I* a,I* b,const I* r,const I* t,int n,const Partido& p){
    // Cada fila de 256 bits lleva las muestras (i,i-1) y (i-2,i-3): cuatro retardos por operación.
    __m256i h[HJ+TC];__m128i g[HJ+2];I f[2*TC];
    for(auto& x:g)x=_mm_setzero_si128();
    if(!historia(a,b,R,g+HJ,1))return 0;
    for(int j=1;j<=R;j++)h[HJ-j]=_mm256_inserti128_si256(_mm256_castsi128_si256(g[HJ-j]),j+2<=R?g[HJ-j-2]:_mm_setzero_si128(),1);
    const __m128i bias=_mm_set_epi32(0,1<<(Q-1),0,1<<(Q-1)),baja=_mm_set1_epi32(65535);
    for(int i=0;i<n;){
        const int q=std::min(TC,n-i);__m256i w=h[HJ-1];__m128i m=_mm_setzero_si128(),x=_mm256_castsi256_si128(w),x1=_mm256_castsi256_si128(h[HJ-2]);
        for(int k=0;k<q;k++){
            __m256i z=_mm256_madd_epi16(w,_mm256_load_si256(reinterpret_cast<const __m256i*>(p.c[0])));
            __m256i s=_mm256_setzero_si256();
            UNIVERSAL_DESPLEGAR
            for(int j=R/4-1;j>=1;j--)s=_mm256_add_epi32(s,_mm256_madd_epi16(h[HJ+k-1-4*j],_mm256_load_si256(reinterpret_cast<const __m256i*>(p.c[2*j]))));
            z=_mm256_add_epi32(z,s);
            const __m128i c=_mm_add_epi32(_mm_add_epi32(_mm256_castsi256_si128(z),_mm256_extracti128_si256(z,1)),bias);
            const __m128i e=_mm_shuffle_epi32(_mm_unpacklo_epi32(_mm_cvtsi32_si128(r[i+k]),_mm_cvtsi32_si128(t[i+k])),_MM_SHUFFLE(1,1,0,0)),y=cerrar(c,e);
            m=_mm_or_si128(m,_mm_xor_si128(y,_mm_srai_epi32(y,31)));
            _mm_storel_epi64(reinterpret_cast<__m128i*>(f+2*k),_mm_shuffle_epi32(y,_MM_SHUFFLE(3,1,2,0)));
            const __m128i nuevo=_mm_or_si128(_mm_slli_epi32(x,16),_mm_and_si128(y,baja));
            w=_mm256_inserti128_si256(_mm256_castsi128_si256(nuevo),x1,1);x1=x;x=nuevo;h[HJ+k]=w;
        }
        if(!entra(m))return i;
        for(int k=0;k<q;k++){a[i+k]=f[2*k];b[i+k]=f[2*k+1];}
        std::memmove(h,h+q,sizeof h[0]*HJ);i+=q;
    }
    return n;
}
// Con SSE4.1 las dos rutas existen y dan lo mismo. Bajo Rosetta gana la de 32 bits; en un x86 de verdad, la cuenta de
// operaciones favorece a la de 16. PETAL_CORTAS=0|1 fuerza una u otra para medirlo.
inline bool usar_cortas=[]{const char* v=std::getenv("PETAL_CORTAS");return v?*v=='1':nivel::actual!=nivel::sse41;}();
template<int R>
inline void ancha(I* a,I* b,const I* r,const I* t,int n,const I* u,const I* v){
    if(nivel::actual>=nivel::avx2)fila_avx2<R>(a,b,r,t,n,u,v);
    else if(nivel::actual>=nivel::sse41)fila_sse41<R>(a,b,r,t,n,u,v);
    else fila_sse2<R>(a,b,r,t,n,u,v);
}
template<int R>
inline void tramos(I* a,I* b,const I* r,const I* t,int n,const I* u,const I* v){
    Partido p;partir<R>(u,v,p);
    int i=0,fallas=0;
    // Si dos tramos seguidos se pasan de 16 bits, el bloque es de rango ancho y no se insiste.
    while(i<n && usar_cortas && p.apto && fallas<2){
        const int hechas=nivel::actual>=nivel::avx2?corta_avx2<R>(a+i,b+i,r+i,t+i,n-i,p):corta_sse2<R>(a+i,b+i,r+i,t+i,n-i,p);
        fallas=hechas?0:fallas+1;i+=hechas;if(i>=n)return;
        const int m=std::min(TC,n-i);ancha<R>(a+i,b+i,r+i,t+i,m,u,v);i+=m;
    }
    if(i<n)ancha<R>(a+i,b+i,r+i,t+i,n-i,u,v);
}
#undef UNIVERSAL_P
#endif
// Escalar: dos muestras por vuelta, así cada muestra y cada coeficiente se cargan una sola vez para las dos.
// Los dos canales comparten R retardos; los que le sobran al más largo (siempre a) se pagan una sola vez.
template<int R>
UNIVERSAL_FUERA void fila_escalar(I* __restrict a,I* __restrict b,const I* __restrict r,const I* __restrict t,int n,const I* __restrict u,const I* __restrict v,int largo){
    constexpr D bias=1u<<(Q-1);
    int i=0;
    for(;i+2<=n;i+=2){
        L c=u[largo-1],x=a[i-largo];D s=bias+D(c*x),w=bias;
        for(int j=largo-2;j>=R;j--){x=a[i-1-j];w+=D(c*x);c=u[j];s+=D(c*x);}
        if(largo>R){x=a[i-R];w+=D(c*x);c=u[R-1];s+=D(c*x);}
        L d=v[R-1],y=b[i-R];D z=bias+D(d*y),q=bias;
        UNIVERSAL_DESPLEGAR
        for(int j=R-2;j>=0;j--){
            x=a[i-1-j];y=b[i-1-j];w+=D(c*x);q+=D(d*y);
            c=u[j];d=v[j];s+=D(c*x);z+=D(d*y);
        }
        const I e=I(U(r[i])+U(s>>Q)),f=I(U(t[i])+U(z>>Q)),g=I(U(r[i+1])+U((w+D(c*e))>>Q)),h=I(U(t[i+1])+U((q+D(d*f))>>Q));
        a[i]=e;b[i]=f;a[i+1]=g;b[i+1]=h;
    }
    if(i<n){
        D s=bias,z=bias;
        for(int j=0;j<largo;j++)s+=D(L(u[j])*a[i-j-1]);
        for(int j=0;j<R;j++)z+=D(L(v[j])*b[i-j-1]);
        a[i]=I(U(r[i])+U(s>>Q));b[i]=I(U(t[i])+U(z>>Q));
    }
}
inline bool escalar(I* a,I* b,const I* r,const I* t,int n,const Predictor& p,const Predictor& q){
    if(p.n<q.n)return escalar(b,a,t,r,n,q,p);
    const int largo=std::max(4,(p.n+3)&~3);
    switch(std::max(4,(q.n+3)&~3)){
        #define JUNCO(o) case o:fila_escalar<o>(a,b,r,t,n,p.a,q.a,largo);return true;
        JUNCO(4) JUNCO(8) JUNCO(12) JUNCO(16) JUNCO(20) JUNCO(24) JUNCO(28) JUNCO(32) JUNCO(36) JUNCO(40) JUNCO(44) JUNCO(48)
        #undef JUNCO
    }
    return false;
}
inline bool leer(I* a,I* b,const I* r,const I* t,int n,const Predictor& p,const Predictor& q){
    if(p.fixed || q.fixed || std::max(p.n,q.n)>48)return false;
#ifdef UNIVERSAL_X86
    if(nivel::actual<nivel::sse2)
#endif
        return escalar(a,b,r,t,n,p,q);
#ifdef UNIVERSAL_X86
    switch((std::max(p.n,q.n)+3)&~3){
        #define JUNCO(o) case o:tramos<o>(a,b,r,t,n,p.a,q.a);\
            return true;
        JUNCO(4) JUNCO(8) JUNCO(12) JUNCO(16) JUNCO(20) JUNCO(24) JUNCO(28) JUNCO(32) JUNCO(36) JUNCO(40) JUNCO(44) JUNCO(48)
        #undef JUNCO
    }
    return false;
#endif
}
}

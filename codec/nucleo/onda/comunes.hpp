// Mejoras del lector que sirven igual para Junco 1 y para los carriles: síntesis de bandas.
// El original, fuera de ARM, recorta los índices en cada coeficiente. Acá sólo se recorta en los bordes.
// Mismos resultados, bit a bit.
#pragma once
#include "nivel.hpp"
#if defined(UNIVERSAL_COMUN) && !defined(__aarch64__)
namespace comunes {
#define UNIVERSAL_L(p) _mm_loadu_si128(reinterpret_cast<const __m128i*>(p))
#define UNIVERSAL_L2(p) _mm256_loadu_si256(reinterpret_cast<const __m256i*>(p))
#ifdef UNIVERSAL_X86
// Producto módulo 2^32: SSE2 no lo tiene, así que los carriles pares e impares van en dos sumas de 64 bits.
template<const auto& C,bool update,int gain,int sh>
UNIVERSAL_FUERA int medio_sse2(int32_t* __restrict dst,int i,int end,const int32_t* __restrict src,int bias){
    constexpr int k=sizeof(C)/sizeof(C[0]);
    const __m128i s=_mm_set1_epi32(bias),baja=_mm_set_epi32(0,-1,0,-1);
    for(;i+2<=end;i+=2){
        const int32_t* p=src+2*(i-int(update));
        __m128i a=_mm_setzero_si128(),b=a;
        UNIVERSAL_DESPLEGAR
        for(int j=0;j<k;j++){
            const __m128i x=_mm_add_epi32(UNIVERSAL_L(p-2*j),UNIVERSAL_L(p+2*j+2)),c=_mm_set1_epi32(gain*C[j]);
            a=_mm_add_epi64(a,_mm_mul_epu32(x,c));b=_mm_add_epi64(b,_mm_mul_epu32(_mm_srli_epi64(x,32),c));
        }
        const __m128i z=_mm_add_epi32(_mm_or_si128(_mm_and_si128(a,baja),_mm_slli_epi64(b,32)),_mm_add_epi32(_mm_slli_epi32(UNIVERSAL_L(dst+2*i),sh),s));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dst+2*i),_mm_srai_epi32(z,sh));
    }
    return i;
}
template<const auto& C,bool update,int gain,int sh>
UNIVERSAL_PARA("avx2") UNIVERSAL_FUERA int medio_avx2(int32_t* __restrict dst,int i,int end,const int32_t* __restrict src,int bias){
    constexpr int k=sizeof(C)/sizeof(C[0]);
    const __m256i s=_mm256_set1_epi32(bias);
    for(;i+4<=end;i+=4){
        const int32_t* p=src+2*(i-int(update));
        __m256i z=_mm256_add_epi32(_mm256_slli_epi32(UNIVERSAL_L2(dst+2*i),sh),s);
        UNIVERSAL_DESPLEGAR
        for(int j=0;j<k;j++)z=_mm256_add_epi32(z,_mm256_mullo_epi32(_mm256_add_epi32(UNIVERSAL_L2(p-2*j),UNIVERSAL_L2(p+2*j+2)),_mm256_set1_epi32(gain*C[j])));
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(dst+2*i),_mm256_srai_epi32(z,sh));
    }
    return i;
}
#endif
// Los dos canales viajan en una palabra de 64 bits, izquierda + derecha*2^32, y un multiplicador sirve a ambos.
// Vale mientras la suma de la mitad baja entre en 32 bits con signo; si no, se vuelve al camino general.
constexpr int TRAMO=256;
template<const auto& C> constexpr int64_t absoluta(){int64_t s=0;for(auto c:C)s+=c<0?-int64_t(c):c;return s;}
template<const auto& C,bool update,int gain,int sh>
UNIVERSAL_FUERA int medio_doble(int32_t* __restrict dst,int i,int end,const int32_t* __restrict src,int bias){
    constexpr int k=sizeof(C)/sizeof(C[0]);constexpr uint32_t cota=uint32_t(0x7fffffffLL/(2*absoluta<C>()));
    uint64_t w[TRAMO+2*k];
    while(i<end){
        const int n=std::min(TRAMO,end-i);const int32_t* p=src+2*(i-int(update)-k+1);uint32_t m=0;
        for(int j=0;j<n+2*k-1;j++){
            const int32_t a=p[2*j];w[j]=uint64_t(int64_t(a))+(uint64_t(uint32_t(p[2*j+1]))<<32);m|=uint32_t(a^(a>>31));
        }
        if(m>cota)break;
        const uint64_t* q=w+k-1;int32_t* d=dst+2*i;
        auto cerrar=[&](int t,uint64_t a){
            const uint32_t u=uint32_t(a),v=uint32_t(a>>32)+(u>>31);
            d[2*t]=int32_t((uint32_t(d[2*t])<<sh)+uint32_t(bias)+u*uint32_t(gain))>>sh;
            d[2*t+1]=int32_t((uint32_t(d[2*t+1])<<sh)+uint32_t(bias)+v*uint32_t(gain))>>sh;
        };
        int t=0;
        for(;t+2<=n;t+=2){
            uint64_t a=0,b=0;
            UNIVERSAL_DESPLEGAR
            for(int j=0;j<k;j++){const uint64_t c=uint64_t(int64_t(C[j]));a+=(q[t-j]+q[t+j+1])*c;b+=(q[t+1-j]+q[t+j+2])*c;}
            cerrar(t,a);cerrar(t+1,b);
        }
        if(t<n){
            uint64_t a=0;for(int j=0;j<k;j++)a+=(q[t-j]+q[t+j+1])*uint64_t(int64_t(C[j]));
            cerrar(t,a);
        }
        i+=n;
    }
    return i;
}
#ifdef UNIVERSAL_X86
// Muestras que entran en 16 bits: pmaddwd suma las dos del par simétrico con su coeficiente.
template<const auto& C,bool update,int gain,int sh>
UNIVERSAL_FUERA int medio_corto(int32_t* __restrict dst,int i,int end,const int32_t* __restrict src,int bias){
    constexpr int k=sizeof(C)/sizeof(C[0]);
    alignas(16) int16_t w[2*(TRAMO+2*k)+16];const __m128i s=_mm_set1_epi32(bias);
    while(i+4<=end){
        const int n=std::min(TRAMO,(end-i)&~3),largo=2*(n+2*k-1);const int32_t* p=src+2*(i-int(update)-k+1);
        __m128i m=_mm_setzero_si128();int j=0;
        for(;j+8<=largo;j+=8){
            const __m128i a=UNIVERSAL_L(p+j),b=UNIVERSAL_L(p+j+4);
            m=_mm_or_si128(m,_mm_or_si128(_mm_xor_si128(a,_mm_srai_epi32(a,31)),_mm_xor_si128(b,_mm_srai_epi32(b,31))));
            _mm_storeu_si128(reinterpret_cast<__m128i*>(w+j),_mm_packs_epi32(a,b));
        }
        int32_t resto=0;for(;j<largo;j++){resto|=p[j]^(p[j]>>31);w[j]=int16_t(p[j]);}
        m=_mm_srli_epi32(m,15);
        if(resto>>15 || _mm_movemask_epi8(_mm_cmpeq_epi32(m,_mm_setzero_si128()))!=0xffff)break;
        const int16_t* q=w+2*(k-1);int32_t* d=dst+2*i;
        for(int t=0;t<n;t+=4){
            __m128i a=_mm_add_epi32(_mm_slli_epi32(UNIVERSAL_L(d+2*t),sh),s),b=_mm_add_epi32(_mm_slli_epi32(UNIVERSAL_L(d+2*t+4),sh),s);
            UNIVERSAL_DESPLEGAR
            for(int h=0;h<k;h++){
                const __m128i x=UNIVERSAL_L(q+2*(t-h)),y=UNIVERSAL_L(q+2*(t+h+1)),c=_mm_set1_epi16(int16_t(gain*C[h]));
                a=_mm_add_epi32(a,_mm_madd_epi16(_mm_unpacklo_epi16(x,y),c));b=_mm_add_epi32(b,_mm_madd_epi16(_mm_unpackhi_epi16(x,y),c));
            }
            _mm_storeu_si128(reinterpret_cast<__m128i*>(d+2*t),_mm_srai_epi32(a,sh));_mm_storeu_si128(reinterpret_cast<__m128i*>(d+2*t+4),_mm_srai_epi32(b,sh));
        }
        i+=n;
    }
    return i;
}
template<const auto& C,bool update,int gain,int sh>
UNIVERSAL_PARA("avx2") UNIVERSAL_FUERA int medio_corto2(int32_t* __restrict dst,int i,int end,const int32_t* __restrict src,int bias){
    constexpr int k=sizeof(C)/sizeof(C[0]);
    alignas(32) int16_t w[2*(TRAMO+2*k)+16];const __m256i s=_mm256_set1_epi32(bias);
    while(i+8<=end){
        const int n=std::min(TRAMO,(end-i)&~7),largo=2*(n+2*k-1);const int32_t* p=src+2*(i-int(update)-k+1);
        __m256i m=_mm256_setzero_si256();int j=0;
        for(;j+16<=largo;j+=16){
            const __m256i a=UNIVERSAL_L2(p+j),b=UNIVERSAL_L2(p+j+8);
            m=_mm256_or_si256(m,_mm256_or_si256(_mm256_xor_si256(a,_mm256_srai_epi32(a,31)),_mm256_xor_si256(b,_mm256_srai_epi32(b,31))));
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(w+j),_mm256_permute4x64_epi64(_mm256_packs_epi32(a,b),0xd8));
        }
        int32_t resto=0;for(;j<largo;j++){resto|=p[j]^(p[j]>>31);w[j]=int16_t(p[j]);}
        m=_mm256_srli_epi32(m,15);
        if(resto>>15 || !_mm256_testz_si256(m,m))break;
        const int16_t* q=w+2*(k-1);int32_t* d=dst+2*i;
        for(int t=0;t<n;t+=8){
            __m256i a=_mm256_setzero_si256(),b=a;
            UNIVERSAL_DESPLEGAR
            for(int h=0;h<k;h++){
                const __m256i x=UNIVERSAL_L2(q+2*(t-h)),y=UNIVERSAL_L2(q+2*(t+h+1)),c=_mm256_set1_epi16(int16_t(gain*C[h]));
                a=_mm256_add_epi32(a,_mm256_madd_epi16(_mm256_unpacklo_epi16(x,y),c));b=_mm256_add_epi32(b,_mm256_madd_epi16(_mm256_unpackhi_epi16(x,y),c));
            }
            const __m256i u=_mm256_permute2x128_si256(a,b,0x20),v=_mm256_permute2x128_si256(a,b,0x31);
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(d+2*t),_mm256_srai_epi32(_mm256_add_epi32(u,_mm256_add_epi32(_mm256_slli_epi32(UNIVERSAL_L2(d+2*t),sh),s)),sh));
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(d+2*t+8),_mm256_srai_epi32(_mm256_add_epi32(v,_mm256_add_epi32(_mm256_slli_epi32(UNIVERSAL_L2(d+2*t+8),sh),s)),sh));
        }
        i+=n;
    }
    return i;
}
#endif
template<const auto& C,bool update,int gain,int sh>
inline int medio(int32_t* __restrict dst,int i,int end,const int32_t* __restrict src,int bias){
    constexpr int k=sizeof(C)/sizeof(C[0]);
#ifdef UNIVERSAL_X86
    while(nivel::actual>=nivel::avx2 && i+4<=end){
        i=medio_corto2<C,update,gain,sh>(dst,i,end,src,bias);
        i=medio_avx2<C,update,gain,sh>(dst,i,std::min(end,i+TRAMO),src,bias);
    }
    // Si un tramo no entra en 16 bits, ese tramo va por el camino de 32 y después se vuelve a probar.
    while(nivel::actual>=nivel::sse2 && i+2<=end){
        i=medio_corto<C,update,gain,sh>(dst,i,end,src,bias);
        i=medio_sse2<C,update,gain,sh>(dst,i,std::min(end,i+TRAMO),src,bias);
    }
#endif
    while(i<end){
        i=medio_doble<C,update,gain,sh>(dst,i,end,src,bias);
        const int hasta=std::min(end,i+TRAMO);
      for(;i<hasta;i++){
        const int32_t* p=src+2*(i-int(update));
        uint32_t a=(uint32_t(dst[2*i])<<sh)+uint32_t(bias),b=(uint32_t(dst[2*i+1])<<sh)+uint32_t(bias);
        UNIVERSAL_DESPLEGAR
        for(int j=0;j<k;j++){
            const uint32_t c=uint32_t(gain*C[j]);
            a+=c*(uint32_t(p[-2*j])+uint32_t(p[2*j+2]));b+=c*(uint32_t(p[-2*j+1])+uint32_t(p[2*j+3]));
        }
        dst[2*i]=int32_t(a)>>sh;dst[2*i+1]=int32_t(b)>>sh;
      }
    }
    return i;
}
// Bandas de 24 bits: coeficientes de hasta 27 bits y sumas de 64.
// Las muestras entran en 24 bits (el lector lo comprueba antes), así que a+b+2^25 no es negativo.
#ifdef UNIVERSAL_X86
template<const auto& C,bool update,int sign>
UNIVERSAL_FUERA int ancho_sse2(int32_t* __restrict dst,int i,int end,const int32_t* __restrict src){
    constexpr int k=sizeof(C)/sizeof(C[0]),shift=update?27:26;
    constexpr int64_t inicio=[]{int64_t s=(1LL<<(shift-1))-int(sign<0);for(auto c:C)s-=int64_t(sign)*c*(1<<25);return s;}();
    const __m128i s=_mm_set1_epi64x(inicio),m=_mm_set1_epi32(1<<25),baja=_mm_set_epi32(0,-1,0,-1);
    for(;i+2<=end;i+=2){
        const int32_t* p=src+2*(i-int(update));
        __m128i a=s,b=s;
        UNIVERSAL_DESPLEGAR
        for(int j=0;j<k;j++){
            const int c=sign*C[j];
            const __m128i x=_mm_add_epi32(_mm_add_epi32(UNIVERSAL_L(p-2*j),UNIVERSAL_L(p+2*j+2)),m),q=_mm_set1_epi32(c<0?-c:c);
            const __m128i u=_mm_mul_epu32(x,q),v=_mm_mul_epu32(_mm_srli_epi64(x,32),q);
            if(c<0){a=_mm_sub_epi64(a,u);b=_mm_sub_epi64(b,v);}else{a=_mm_add_epi64(a,u);b=_mm_add_epi64(b,v);}
        }
        const __m128i z=_mm_or_si128(_mm_and_si128(_mm_srli_epi64(a,shift),baja),_mm_slli_epi64(_mm_srli_epi64(b,shift),32));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dst+2*i),_mm_srai_epi32(_mm_slli_epi32(_mm_add_epi32(z,UNIVERSAL_L(dst+2*i)),8),8));
    }
    return i;
}
template<const auto& C,bool update,int sign>
UNIVERSAL_PARA("avx2") UNIVERSAL_FUERA int ancho_avx2(int32_t* __restrict dst,int i,int end,const int32_t* __restrict src){
    constexpr int k=sizeof(C)/sizeof(C[0]),shift=update?27:26;
    const __m256i s=_mm256_set1_epi64x((1LL<<(shift-1))-int(sign<0)),baja=_mm256_set1_epi64x(0xffffffffLL);
    for(;i+4<=end;i+=4){
        const int32_t* p=src+2*(i-int(update));
        __m256i a=s,b=s;
        UNIVERSAL_DESPLEGAR
        for(int j=0;j<k;j++){
            const __m256i x=_mm256_add_epi32(UNIVERSAL_L2(p-2*j),UNIVERSAL_L2(p+2*j+2)),q=_mm256_set1_epi32(sign*C[j]);
            a=_mm256_add_epi64(a,_mm256_mul_epi32(x,q));b=_mm256_add_epi64(b,_mm256_mul_epi32(_mm256_srli_epi64(x,32),q));
        }
        const __m256i z=_mm256_or_si256(_mm256_and_si256(_mm256_srli_epi64(a,shift),baja),_mm256_slli_epi64(_mm256_srli_epi64(b,shift),32));
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(dst+2*i),_mm256_srai_epi32(_mm256_slli_epi32(_mm256_add_epi32(z,UNIVERSAL_L2(dst+2*i)),8),8));
    }
    return i;
}
#endif
template<const auto& C,bool update,int sign>
inline void paso(int32_t* __restrict dst,int n,const int32_t* __restrict src,int m){
    constexpr int k=sizeof(C)/sizeof(C[0]);
    const int inicio=std::min(n,k-1+int(update)),fin=std::max(inicio,std::min(n,m-k+int(update)));
    segment<C,update,sign,true>(dst,0,inicio,src,m);
    int i=inicio;
#ifdef UNIVERSAL_X86
    if(nivel::actual>=nivel::avx2)i=ancho_avx2<C,update,sign>(dst,i,fin,src);
    if(nivel::actual>=nivel::sse2)i=ancho_sse2<C,update,sign>(dst,i,fin,src);
#endif
    segment<C,update,sign,false>(dst,i,fin,src,m);
    segment<C,update,sign,true>(dst,fin,n,src,m);
}
template<const auto& C>
inline int banda(int32_t* a,int n,int32_t* b,int m,int inversa){
    if(inversa){paso<C,true,-1>(a,n,b,m);paso<C,false,1>(b,m,a,n);}
    else{paso<C,false,-1>(b,m,a,n);paso<C,true,1>(a,n,b,m);}
    return 0;
}
#undef UNIVERSAL_L
#undef UNIVERSAL_L2
}
#endif

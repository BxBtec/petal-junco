// Restauración por tramos del redondeo exacto de PETAL. La forma escalar
// de molde::blend sigue atendiendo el fundido y los retardos muy breves.
#pragma once
#include "../memoria/motivos.hpp"
#include <type_traits>

namespace petal::ruta::exacto {
using onda::I;
using onda::U;
using onda::L;
using memoria::Link;
inline constexpr int tramo=1024;
inline constexpr int mascara=memoria::MaxDelay;
static_assert(mascara==(1<<24)-1 && memoria::P==5 && memoria::Frac==11);

namespace interno {
template<int K,bool lado,class T>
inline void producto(T* __restrict out,const I* const* src,const int* ganancia,int n){
    if constexpr(!K){
        std::fill_n(out,n,T(0));
        return;
    }
    int i=0;
#if defined(__aarch64__)
    const auto uno=vdupq_n_s32(1);
    for(;i+4<=n;i+=4){
        int32x4_t m=vdupq_n_s32(0);
        int64x2_t a=vdupq_n_s64(0),b=a;
        #pragma clang loop unroll(full)
        for(int k=0;k<K;k++){
            auto v=vld2q_s32(src[k]+2*i);
            int32x4_t u=v.val[1];
            if constexpr(!lado)u=vaddq_s32(vshlq_n_s32(v.val[0],1),vandq_s32(u,uno));
            if constexpr(std::is_same_v<T,U>)m=vmlaq_n_s32(m,u,ganancia[k]);
            else{
                a=vmlal_n_s32(a,vget_low_s32(u),ganancia[k]);
                b=vmlal_high_n_s32(b,u,ganancia[k]);
            }
        }
        if constexpr(std::is_same_v<T,U>)vst1q_u32(out+i,vreinterpretq_u32_s32(m));
        else {vst1q_s64(out+i,a);vst1q_s64(out+i+2,b);}
    }
#endif
    for(;i<n;i++){
        T suma=0;
        #pragma GCC unroll 5
        for(int k=0;k<K;k++){
            auto p=src[k]+2*i;
            I valor=lado?p[1]:I(2*U(p[0])+(U(p[1])&1));
            suma+=T(valor)*T(ganancia[k]);
        }
        out[i]=suma;
    }
}
template<bool lado,class T>
inline void aplicar(T* out,const I* const* src,int n,int k,const int* ganancia){
    switch(k){
        case 0:producto<0,lado>(out,src,ganancia,n);return;
        case 1:producto<1,lado>(out,src,ganancia,n);return;
        case 2:producto<2,lado>(out,src,ganancia,n);return;
        case 3:producto<3,lado>(out,src,ganancia,n);return;
        case 4:producto<4,lado>(out,src,ganancia,n);return;
        case 5:producto<5,lado>(out,src,ganancia,n);return;
    }
}
template<bool lado,class T>
inline void canal(T* out,const I* const* src,int n,const Link& v){
    int g[memoria::P]{};
    int suma=0;
    for(int j=0;j<v.k;j++)suma+=(g[j]=v.delta(j));
    int den=std::abs(suma);
    constexpr int unidad=memoria::Unit;
    bool corregir=den!=unidad && std::abs(den-unidad)<=4;
    if(corregir && v.k==1){
        // Al haber un solo término el cociente es exacto para toda muestra.
        g[0]=suma<0?-unidad:unidad;
        corregir=false;
    }
    if constexpr(std::is_same_v<T,U>){
        if(corregir){
            // La normalización por un denominador distinto de 2048 rompe
            // la congruencia de 32 bits. Se usa el acumulador completo.
            alignas(64) L w[tramo];
            aplicar<lado>(w,src,n,v.k,g);
            for(int i=0;i<n;i++)out[i]=U(w[i]*unidad/den);
            return;
        }
    }
    aplicar<lado>(out,src,n,v.k,g);
    if constexpr(std::is_same_v<T,L>){
        if(corregir)for(int i=0;i<n;i++)out[i]=out[i]*unidad/den;
    }
}
template<class T>
inline void combinar(I* __restrict x,I* __restrict destino,const T* __restrict medio,
                     const T* __restrict lado,int n){
    for(int i=0;i<n;i++){
        T a=medio[i]+2048,b=lado[i];
        U izq=U(x[2*i])+U((a+b)>>12);
        U der=U(x[2*i+1])+U((a-b)>>12);
        I l,r;
        if constexpr(std::is_same_v<T,U>){l=int16_t(izq);r=int16_t(der);}
        else{l=I(izq<<8)>>8;r=I(der<<8)>>8;}
        x[2*i]=l;x[2*i+1]=r;
        destino[2*i]=(l+r)>>1;destino[2*i+1]=l-r;
    }
}
template<class T>
inline void par(I* x,I* dst,const I* const* a,const I* const* b,const Link* enlaces,int n){
    alignas(64) T v[2][tramo];
    canal<false>(v[0],a,n,enlaces[0]);
    canal<true>(v[1],b,n,enlaces[1]);
    // El anillo puede solaparse consigo mismo cerca del retardo máximo.
    // Se termina de leer AMBOS canales antes de modificar el historial.
    combinar(x,dst,v[0],v[1],n);
}
}
// Usar exclusivamente después de validar los dos enlaces con music::parse,
// fuera de la zona de cruce y con historial centro/lateral de Onda. Devuelve
// pares reconstruidos. Cero deja la muestra actual para la rutina escalar.
inline int restaurar(I* x,I* historial,int pos,int n,U stride,const Link* enlaces){
    if(!x || !historial || !enlaces || n<16 || pos<0 || (stride!=4 && stride!=6))return 0;
    int inicio=pos&mascara;
    n=std::min({tramo,n,mascara+1-inicio});
    const I* src[2][memoria::P]{};
    for(int c=0;c<2;c++){
        auto& v=enlaces[c];
        if(v.k<0 || v.k>memoria::P || (v.equal && v.k<2))return 0;
        for(int j=0;j<v.k;j++){
            int d=v.delay[j];
            if(d<16 || d>pos || d>mascara || v.delta(j)<-8191 || v.delta(j)>8191)return 0;
            int p=(pos-d)&mascara;
            n=std::min({n,d,mascara+1-p});
            src[c][j]=historial+2*p;
        }
    }
    if(n<16)return 0;
    auto destino=historial+2*inicio;
    if(!enlaces[0].k && !enlaces[1].k){
        for(int j=0;j<2*n;j+=2){
            destino[j]=I(U(x[j])+U(x[j+1]))>>1;
            destino[j+1]=I(U(x[j])-U(x[j+1]));
        }
    }else if(stride==4){
        // Un acarreo de 32 bits cambia el predictor redondeado en 2^20.
        // Ese múltiplo desaparece al recuperar los 16 bits de cada canal.
        interno::par<U>(x,destino,src[0],src[1],enlaces,n);
    }else interno::par<L>(x,destino,src[0],src[1],enlaces,n);
    return n;
}
}

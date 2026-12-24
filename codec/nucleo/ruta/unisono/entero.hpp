// Sustracción exacta de una combinación Q11. Sólo acelera la búsqueda.
// No cambia cómo se calcula, se escribe ni se lee cada enlace.
#pragma once
#include <algorithm>
#include <cstdint>
#include "../../onda/innov.hpp"
#if defined(__aarch64__) && !defined(PETAL_ENTERO_PORTABLE)
#include <arm_neon.h>
#endif

namespace petal::ruta::entero {
using I=std::int32_t;
using U=std::uint32_t;
using L=std::int64_t;

template<int K,class Link>
inline void restar(const Link& l,onda::Fuente x,I* r,int n){
    const I* y[K];
    I g[K];
    U juntos=0;
    for(int j=0;j<K;j++){
        y[j]=x-l.delay[j];
        g[j]=l.delta(j);
        juntos|=U(g[j]);
    }
    // Si todos los pesos son enteros, el resultado se puede calcular
    // directamente en Z / 2^32. No se necesita desplazar el acumulador.
    if(!(juntos&2047)){
        U b[K];
        for(int j=0;j<K;j++)b[j]=U(g[j]>>11);
        for(int i=0;i<n;i++){
            U v=U(x[i]);
            for(int j=0;j<K;j++)v-=b[j]*U(y[j][i]);
            r[i]=I(v);
        }
        return;
    }
    int i=0;
#if defined(__aarch64__) && !defined(PETAL_ENTERO_PORTABLE)
    // Suma en 64 bits por carril, incluida la última multiplicación.
    // RSHRN agrega 2^10 antes de desplazar tanto para x<0 como para x>=0.
    auto cuatro=[&](int p){
        auto a=vld1q_s32(y[0]+p);
        auto lo=vmull_n_s32(vget_low_s32(a),g[0]);
        auto hi=vmull_high_n_s32(a,g[0]);
        for(int j=1;j<K;j++){
            auto z=vld1q_s32(y[j]+p);
            lo=vmlal_n_s32(lo,vget_low_s32(z),g[j]);
            hi=vmlal_high_n_s32(hi,z,g[j]);
        }
        auto estimado=vrshrn_high_n_s64(vrshrn_n_s64(lo,11),hi,11);
        vst1q_s32(r+p,vsubq_s32(vld1q_s32(x+p),estimado));
    };
    for(;i+8<=n;i+=8){cuatro(i);cuatro(i+4);}
    if(i+4<=n){cuatro(i);i+=4;}
#endif
    for(;i<n;i++){
        L v=1024;
        for(int j=0;j<K;j++)v+=L(g[j])*y[j][i];
        r[i]=I(U(x[i])-U(v>>11));
    }
}

// Las llamadas del buscador entregan una zona de error independiente.
// Si otra llamada superpone el destino a la señal, mantener la semántica
// original de leer una muestra y escribirla antes de pasar a la siguiente.
template<class Link>
inline void codificar(const Link& l,onda::Fuente x,I* r,int n){
    if(!l.k){std::copy_n(x.p,n,r);return;}
    int lejos=l.delay[0];
    for(int j=1;j<l.k;j++)lejos=std::max(lejos,l.delay[j]);
    if(!x.v && reinterpret_cast<std::uintptr_t>(r)<reinterpret_cast<std::uintptr_t>(x.p+n) &&
       reinterpret_cast<std::uintptr_t>(x.p-lejos)<reinterpret_cast<std::uintptr_t>(r+n)){
        for(int i=0;i<n;i++){
            L v=1024;
            for(int j=0;j<l.k;j++)v+=L(l.delta(j))*x[i-l.delay[j]];
            r[i]=I(U(x[i])-U(v>>11));
        }
        return;
    }
    switch(l.k){
        case 1:return restar<1>(l,x,r,n);
        case 2:return restar<2>(l,x,r,n);
        case 3:return restar<3>(l,x,r,n);
        case 4:return restar<4>(l,x,r,n);
        case 5:return restar<5>(l,x,r,n);
    }
}
}

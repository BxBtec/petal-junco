// PETAL Red para Onda. Solo para el escritor. Mismos índices que perfiles.hpp.
#pragma once
#include "rasgos_onda.hpp"
#include "resultados/onda/modelo_onda.hpp"

namespace petal::red_onda {
using Costes=std::array<float,6>;

inline Costes estimar(const int32_t* x,int n,int hz){
    namespace m=modelo_onda;
    constexpr bool tono=m::inv[40]!=0.f;
    auto u=rasgos::observar(x,n,hz,tono);
    static_assert(u.size()==48);
    for(int i=0;i<48;++i)u[i]=std::clamp((u[i]-m::media[i])*m::inv[i],-3.f,3.f);
    float h[12],y[5];
    for(int j=0;j<12;++j){
        float v=0;
        for(int i=0;i<48;++i)v+=float(m::w0[j*48+i])*u[i];
        h[j]=std::max(0.f,v*m::s0[0]+m::b0[j]);
    }
    for(int j=0;j<5;++j){
        float v=0;
        for(int i=0;i<12;++i)v+=float(m::w1[j*12+i])*h[i];
        v=std::clamp(v*m::s1[0]+m::b1[j],-4.f,4.f);
        y[j]=(j==0?16.f:4.f)*std::sinh(v);
    }
    return {y[0]+y[1],y[0],y[0]+y[2],y[3],0.f,y[4]};
}

inline int escoger(const Costes& v,float precio){
    int k=0;
    float coste=v[0]+precio*(modelo_onda::ratio[0]-1.f);
    for(int j=1;j<6;++j){
        float a=v[j]+precio*(modelo_onda::ratio[j]-1.f);
        if(a<coste){k=j;coste=a;}
    }
    return k;
}
} // namespace petal::red_onda

namespace petal {
// PCM estéreo intercalado tras el mapa de amplitudes. n está en pares.
inline int elegir(const int32_t* x,int n,int hz){
    return red_onda::escoger(red_onda::estimar(x,n,hz),modelo_onda::precio[0]);
}
inline int elegir_tamano(const int32_t* x,int n,int hz){
    return red_onda::escoger(red_onda::estimar(x,n,hz),0.f);
}
} // namespace petal

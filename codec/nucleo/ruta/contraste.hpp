// Sondas sobre porciones del grupo antes de decidir si hace falta medir
// los dos cuerpos completos. No se transmite ninguna señal incompleta.
#pragma once
#include "../onda/grupos.hpp"
#include "coste.hpp"

namespace petal::ruta::interno {
struct Banda {
    double bruto=0,pred=0,rapido=0;
};

template<int c>
inline Banda energia(const I* x,int n){
#if defined(__clang__)
#endif
    float p=0,q=0,t=0,xx=0,yy=0,xy=0;
    for(int j=2;j<n;j++){
        float a=x[2*j+c],b=x[2*j-2+c],d=x[2*j-4+c];
        p+=std::abs(a);q+=std::abs(a-b);t+=std::abs(a-2*b+d);
        xx+=a*a;yy+=b*b;xy+=a*b;
    }
    float rm=std::sqrt(std::max(0.,(double(xx)-double(xy)*xy/(1.+yy))*(n-2)));
    return {p,std::min({p,q,t}),rm};
}
inline std::array<Banda,8> zonas(const I* x,int n){
    alignas(64) I a[1024],b[1024];
    std::memcpy(a,x,n*8);
    if(onda::ms_before(a,n))onda::center<false>(a,n);
    onda::tree<false>(a,b,n,3,16,true);
    std::array<Banda,8> out;
    int p=0;
    for(int j=0;j<4;j++){
        int m=n>>(j<2?3:4-j);
        out[2*j]=energia<0>(a+2*p,m);
        out[2*j+1]=energia<1>(a+2*p,m);
        p+=m;
    }
    return out;
}
template<int paso,int ancho>
inline std::array<float,6> comparar_zonas(const I* x,const I* y,int n){
    std::array<float,6> ret{};
    for(int base=0;base+paso<=n;base+=paso){
        int p=base+(paso-ancho)/2;
        auto a=zonas(x+2*p,ancho),b=zonas(y+2*p,ancho);
        for(int j=0;j<8;j++){
            int m=paso>>(j<4?3:4-j/2);
            auto gain=[&](double u,double v){
                return float(m*(1./8.)*fijo::log2((u+.2*m)/(v+.2*m)));
            };
            ret[0]+=gain(a[j].bruto,b[j].bruto);
            ret[1]+=gain(a[j].pred,b[j].pred);
            float r=gain(a[j].rapido,b[j].rapido);
            ret[2]+=r;ret[3]+=std::min(0.f,r);
            ret[4+(j>=6)]+=r;
        }
    }
    return ret;
}

// Grupos de prueba formados por ventanas distribuidas. Se respeta el orden
// original de los recortes y no se usa ninguna decisión del archivo final.
template<int partes,int longitud>
inline float sondeo(onda::Job& job,const I* x,const I* y,int n,const onda::Options& perfil){
    if(n<partes*longitud)return 0;
    auto corte=perfil;
    corte.order=std::min(corte.order,8);corte.temporal=0;corte.duration=0;
    corte.causal=0;corte.cross=2;corte.precision=0;corte.columns=0;
    auto medir=[&](const I* datos){
        auto p=job.audio.get();
        for(int j=0;j<partes;j++){
            int i=(n*(2*j+1))/(2*partes)-longitud/2;
            std::memcpy(p+2*j*longitud,datos+2*i,8*longitud);
        }
        job.compress(p,partes*longitud,corte);
        return int(job.size);
    };
    int a=medir(x),b=medir(y);
    return float(a-b)*n/(partes*longitud);
}
}

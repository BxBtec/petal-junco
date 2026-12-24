// Opciones para medir la búsqueda sin FFT. Los modos 00 y 01 aislan
// el efecto del redondeo de los mismos retardos que Acorde 3.
#pragma once
#include "busqueda.hpp"

namespace petal::ruta::unisono {
inline Modo perfil(int k){
    Modo m;
    if(k==0 || k==1){m.exacto=k==0;return m;}
    m.refinar=true;
    if(k==2 || k==3){m.contraste=k==3;return m;}
    m.seleccion=1;m.paso=4096;m.contraste=1;
    if(k==4){m.condicionado=true;return m;}
    m.cantidad=20;
    if(k==5)return m;
    if(k==6){m.seleccion=2;m.mezclar=true;m.contraste=2;return m;}
    if(k==7){m.paso=2048;m.condicionado=true;m.cantidad=10;return m;}
    if(k==8){m.orden=1;return m;}
    m.contraste=0;
    if(k==9)return m;
    if(k==10){m.orden=1;return m;}
    if(k==11){m.condicionado=true;m.cantidad=8;return m;}
    if(k==12){m.seleccion=2;m.mezclar=true;return m;}
    if(k==13){m.seleccion=2;m.mezclar=true;m.orden=1;return m;}
    throw std::runtime_error("Variante de Unísono desconocida");
}
// Una comparación económica entre los dos predictores de residuo.
// Las muestras de cada fragmento se toman de la entrada, antes de elegir
// si se va a aplicar una resta de motivos.
template<int partes=8,int longitud=1024>
inline float paridad(const I* x,int n,onda::Job& job,const onda::Options* perfil){
    if(n<partes*longitud)return 0;
    auto medir=[&](onda::Options op){
        op.order=8;op.cross=2;op.temporal=0;op.causal=0;op.duration=0;
        auto p=job.audio.get();
        for(int j=0;j<partes;j++){
            int i=(n*(2*j+1))/(2*partes)-longitud/2;
            std::memcpy(p+2*j*longitud,x+2*i,8*longitud);
        }
        job.compress(p,partes*longitud,op);
        return int(job.size);
    };
    int base=medir(perfil[0]),b=medir(perfil[1]);
    return float(base-b)*n/(partes*longitud);
}
inline std::array<onda::Options,2> predictores(U stride){
    std::array<onda::Options,2> p{onda::policy("parif"),onda::policy("parib")};
    for(auto& op:p){op.workers=1;op.stride=stride;}
    return p;
}
}

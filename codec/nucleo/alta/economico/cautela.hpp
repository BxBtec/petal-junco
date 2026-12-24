// Comparación de regularizaciones alternativas para el cruce estéreo.
#pragma once
#include "selectivo.hpp"
namespace petal::economico {
template<bool Inv,int W,int F,int G,int Banda=0>
inline void cautela(I* x,int n){
    static_assert(Banda>=0&&Banda<=2);
    auto temporal=[&](){
        if constexpr(Banda==1)agudos<Inv,110>(x,n);
        if constexpr(Banda==2)selectivo<Inv,110>(x,n);
    };
    if constexpr(!Inv)temporal();
    for(int i=0;i<n;i+=4096){
        int m=std::min(4096,n-i);
        cruce<Inv,W,F,G>(x+2*i,x+2*i+m,m);
    }
    if constexpr(Inv)temporal();
}

// Modo 0, sólo cruce. Modo 1, AR selectivo en la mitad superior.
// Modo 2, AR selectivo en ambos lados de la separación.
template<bool Inv,int Modo>
inline void cruce_corto(I* x,int n){cautela<Inv,16,1,16,Modo>(x,n);}
}

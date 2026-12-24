// PETAL Alta. Selección causal sobre las bandas de una cascada de Onda.
// Nunca cambia el primer tramo de 32 pares de cada bloque.
#pragma once
#include "paralelo.hpp"

namespace petal::economico {
template<bool Inv,int Banda,bool Cruce=false>
inline void prefijo(I* x,int n){
    static_assert(Banda>=0&&Banda<=6);
    if constexpr(Inv&&Cruce)grupo<true,1>(x,n);
    // Cada filtro de la cascada coloca las muestras bajas al comienzo.
    // La zona tratada se redondea a bloques enteros, salvo en el grupo final.
    int m=n;
    if(n>=8192){
        for(int i=0;i<Banda;i++)m=(m+1)/2;
        m=std::min(n,(m+4095)&~4095);
    }
    paralelo<Inv,6>(x,m);
    if constexpr(!Inv&&Cruce)grupo<false,1>(x,n);
}
inline U concentracion(const I* x){
    L a=0,b=0,c=0;
    for(int i=2;i<32;i++){
        I v=escala(x[i]);
        a+=L(v)*v;b+=L(v)*escala(x[i-1]);c+=L(v)*escala(x[i-2]);
    }
    if(a<120)return 0;
    int d=std::max(0,int(std::bit_width(D(a)))-22);
    a>>=d;b=std::clamp(b>>d,-a,a);c=std::clamp(c>>d,-a,a);
    return U(std::min<L>(1024,(b*b+c*c)*1024/(a*a)));
}
template<bool Inv,int Umbral,bool Cruce=false>
inline void selectivo(I* x,int n){
    if constexpr(Inv&&Cruce)grupo<true,1>(x,n);
    int activo=-1;
    auto listo=[&](int end){
        if(activo>=0)paralelo<Inv,6>(x+2*activo,end-activo);
        activo=-1;
    };
    for(int i=0;i<n;i+=4096*3){
        int m=std::min(n-i,4096*3);
        int k=0;U total=0;
        for(int j=0;j<m;j+=4096){
            int h=std::min(m-j,4096);
            if(h<32)continue;
            total+=concentracion(x+2*(i+j))+concentracion(x+2*(i+j)+h);
            k+=2;
        }
        if(k&&total>=U(k*Umbral)){
            if(activo<0)activo=i;
        }else if(activo>=0)listo(i);
    }
    listo(n);
    if constexpr(!Inv&&Cruce)grupo<false,1>(x,n);
}

template<bool Inv,int Umbral=0,bool Cruce=false,int Banda=1>
inline void detalle(I* x,int n){
    if constexpr(Inv&&Cruce)grupo<true,1>(x,n);
    int m=n;
    for(int i=0;i<Banda;i++)m=(m+1)/2;
    m=n<8192?0:std::min(n,(m+2047)&~4095);
    if constexpr(Umbral)selectivo<Inv,Umbral>(x,m);
    paralelo<Inv,6>(x+2*m,n-m);
    if constexpr(!Inv&&Cruce)grupo<false,1>(x,n);
}
template<bool Inv,int Umbral=110,bool Cruce=false,int Banda=1>
inline void agudos(I* x,int n){
    if constexpr(Inv&&Cruce)grupo<true,1>(x,n);
    int m=n;
    for(int i=0;i<Banda;i++)m=(m+1)/2;
    m=n<8192?0:std::min(n,(m+2047)&~4095);
    selectivo<Inv,Umbral>(x+2*m,n-m);
    if constexpr(!Inv&&Cruce)grupo<false,1>(x,n);
}
}

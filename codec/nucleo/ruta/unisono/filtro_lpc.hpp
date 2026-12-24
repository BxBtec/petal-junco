// Adapta el criterio por ventana a un grupo de Unísono.
#pragma once
#include "busqueda.hpp"
#include "../filtro_lpc.hpp"

namespace petal::ruta::unisono::filtro_lpc {
inline int depurar(const Indice& a,int pos,int n,const Modo& modo,Referencias& enlaces,
                   int orden=4,double umbral=.05){
    onda::check((modo.paso==2048 || modo.paso==4096) && modo.orden>=1 && modo.orden<=2 &&
                pos>=0 && n>0 && n<=grupo && pos<=a.a.n-n,"Grupo de filtro LPC inválido");
    onda::check(a.hay(modo.orden),"Sin diferencias para el filtro LPC");
    int cantidad=0;
    for(int p=0,j=0;p<n;p+=modo.paso,j++){
        int m=std::min(n-p,modo.paso);
        for(int c=0;c<2;c++){
            auto& v=enlaces[2*j+c];
            if(!v.k)continue;
            auto x=a.dif(modo.orden,c,pos+p,m);
            if(!mantener(x,m,v,orden,umbral))v={};
            cantidad+=v.k>0;
        }
    }
    return cantidad;
}
}

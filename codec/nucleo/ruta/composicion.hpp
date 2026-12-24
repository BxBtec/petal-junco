// PETAL Contrapunto. La salida sigue siendo un Link de Onda. Se aplica
// después de match5 y polish, antes del cruce, el redondeo y la resta.
#pragma once
#include "composicion/intercambio.hpp"

namespace petal::ruta::contrapunto {
using onda::I;
using memoria::Link;

// Los dos niveles corresponden a g06 y g09 en las pruebas de desarrollo.
inline constexpr composicion::Modo regla(int nivel){
    composicion::Modo m;
    m.suma=m.diferencia=m.oculto=m.fijo=true;
    m.filtro=2;m.igual=false;
    m.anclas=nivel==1?2:3;
    m.recortes=nivel==1?6:8;
    m.previos=nivel==1?8:12;
    m.cantidad=nivel==1?4:10;
    m.minimo=nivel==1?.15f:.045f;
    m.exactitud=nivel==1?.95f:.85f;
    m.vecinos=nivel==1?0:1;
    m.errante=nivel==2;
    return m;
}
inline constexpr composicion::Ajuste ajuste(int nivel){
    return {3,nivel==1?2:1,1,true};
}

// x señala al inicio de la ventana de innovaciones y tiene 'pos' muestras
// previas. Ordenar lags con memoria::unique, tal como lo hace Analysis.
inline Link ampliar(onda::Fuente x,int pos,int n,const std::vector<int>& lags,int hz,
                    const memoria::Config& cfg,const Link& previo,int nivel){
    if(!nivel || cfg.match!=5 || cfg.many<memoria::P || !previo.k || pos<16 || n<256)return previo;
    onda::check(n<=memoria::largest && (nivel==1 || nivel==2),"Opción inválida de Contrapunto");
    composicion::Cuenta cuenta;
    return composicion::intercambiar(x,pos,n,lags,hz,cfg,previo,regla(nivel),ajuste(nivel),cuenta);
}
}

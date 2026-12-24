// La regla usa el mismo árbol de correlaciones y la misma aritmética del
// predictor. Sólo cambia la red que estima el valor de abrir cada rama.
#pragma once
#include "atajo.hpp"
#include "../resultados/bosque_extra.hpp"
#include "../resultados/bosque_hermanos.hpp"
#include "../resultados/bosque_margen.hpp"

namespace petal::ruta::ramas::bosque {
struct Regla:atajo::Config {
    int id;
    const Plan& umbrales()const{
        static const Plan planes[]={
            {8,6},{4,4},{2,3},{12,8},{6,6},{4,6},{8,4},{6,4},{3,3},{2,4}
        };
        return planes[id%10];
    }
    std::array<float,2> puntuar(const Datos& d)const{
#ifdef PETAL_UNISONO_CV
        if(pliegue>=0){
            if(id<60)return calcular(extra::pliegues[pliegue],d);
            if(id<70)return calcular(hermanos::pliegues[pliegue],d);
            return calcular(margen::pliegues[pliegue],d);
        }
#endif
        if(id<60)return calcular(extra::red,d);
        if(id<70)return calcular(hermanos::red,d);
        return calcular(margen::red,d);
    }
};
inline Regla config(int id){
    check(id>=50 && id<80,"Regla de Bosque inválida");
    return Regla{atajo::config(34),id};
}
}

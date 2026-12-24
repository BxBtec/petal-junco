#pragma once
#include "grupos.hpp"
namespace onda {
// Perfiles incluidos en la comparación de selectores. El orden y las
// transformaciones de esta lista se fijan antes de evaluar la reserva.
constexpr const char* candidates[]={"directa16","directa32","directa48","cascada16","cascada32","cascada48"};
inline Options candidate(int k){
    check(k>=0 && k<6,"Índice de perfil incorrecto");
    Options o;
    o.order=(1+k%3)*16;
    o.cross=2+k%3;
    o.cascade=k>=3;
    o.depth=o.cascade?6:0;
    return o;
}
}

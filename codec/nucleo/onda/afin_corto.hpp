// El mapa afín (PCM de 24 bits con ganancias sucesivas) sin cargar la obra. Mismas cuentas que
// afines::ajuste::detectar y afines::compactar, en pasadas por el archivo.
#pragma once
#include "afines.hpp"
#include "../alta/rejilla/afines.hpp"
#include <functional>
#include <vector>
namespace onda::affine {
using Modelo=petal::afines::Modelo;
struct Stream {
    // Recorre toda la obra en orden: visita(x, primer par, cantidad).
    using Visita=std::function<void(const I*,int,int)>;
    using Pasada=std::function<void(const Visita&)>;
    Modelo m;
    std::vector<D> ocupados[2];
    std::vector<U> previos[2];
    I cero[2]{};
    static constexpr I radio=1<<23;
    static constexpr U bloques=2*U(radio)/64+1;
    I numero(int c,I v)const{U i=U(v+radio);return I(previos[c][i>>6])+std::popcount(ocupados[c][i>>6]&((D(1)<<(i&63))-1));}
    bool prepare(int n,const Pasada& pasar,Bytes& meta);
    void apply(I* x,U n)const{for(U i=0;i<2*n;i++){const int c=int(i&1);x[i]=numero(c,m.indice(x[i],m.fase[c]))-cero[c];}}
};
}
